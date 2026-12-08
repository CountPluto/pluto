/*
Copyright (C) 2026 Amritpal Singh

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU Affero General Public License as published
by the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/
#pragma once
#ifndef ICE_PDP_TYPES_H
#define ICE_PDP_TYPES_H

#include "bus_access.hpp"
#include "devices/ke11a.hpp"
#include "devices/kl11.hpp"
#include "devices/kw11l.hpp"
#include "devices/rf11.hpp"
#include "devices/switch_register.hpp"
#include "interrupt.hpp"

#include <array>
#include <concepts>
#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>

namespace Types {

enum Registers
{
  r0 = 0,
  r1 = 1,
  r2 = 2,
  r3 = 3,
  r4 = 4,
  r5 = 5,
  r6 = 6,
  r7 = 7,
  stack_pointer = 6,
  program_counter = 7,
  status = 8
};

using RegistersT = std::array<uint16_t, 9>;
using RamT = std::array<uint8_t, 56 * 1024>;

struct InterruptRequest
{
  Interrupt interrupt;
  std::size_t source; // 0 = injected/manual, 1+ = device tuple index
};

struct BusAccessEvent
{
  std::uint16_t address;
  std::uint16_t value;
  bool write;
  bool byte;
};

using BusAccessLogger = void (*)(void*, const BusAccessEvent&);

// Fixed peripherals are composed into a Bus with a compile-time tuple. There
// is deliberately no runtime device interface: each device is a concrete type
// and dispatch is resolved by the compiler.
template<class Device>
concept DeviceConcept = requires(Device device,
                                 const Device const_device,
                                 std::uint16_t offset,
                                 std::uint16_t value) {
  { Device::base } -> std::convertible_to<std::uint16_t>;
  { Device::size } -> std::convertible_to<std::uint16_t>;
  { const_device.read_word(offset) } -> std::same_as<std::uint16_t>;
  { device.write_word(offset, value) } -> std::same_as<void>;
  { const_device.read_byte(offset) } -> std::same_as<std::uint8_t>;
  { device.write_byte(offset, static_cast<std::uint8_t>(value)) } ->
    std::same_as<void>;
  { device.reset() } -> std::same_as<void>;
  { device.tick() } -> std::same_as<void>;
  { const_device.pending_interrupt() } ->
    std::same_as<std::optional<Types::Interrupt>>;
};

template<DeviceConcept... Devices>
class BasicBus
{
public:
  static constexpr std::uint16_t io_base = 0160000;

  BasicBus()
  {
    std::apply([this](auto&... device) { (attach_device(device), ...); },
               devices_);
  }

  void reset()
  {
    ram_.fill(0);
    reset_devices();
  }

  void reset_devices()
  {
    std::apply([](auto&... device) { (device.reset(), ...); }, devices_);
    pending_interrupt_.reset();
    bus_error_ = false;
  }

  void request_interrupt(const Interrupt interrupt) noexcept
  {
    if (!pending_interrupt_ || interrupt.priority > pending_interrupt_->priority) {
      pending_interrupt_ = interrupt;
    }
  }

  [[nodiscard]] std::optional<InterruptRequest> pending_interrupt() const
  {
    std::optional<InterruptRequest> pending;
    if (pending_interrupt_) {
      pending = InterruptRequest{ *pending_interrupt_, 0 };
    }

    std::size_t source = 1;
    const auto merge = [&pending, &source](const auto& device) {
      const std::optional<Interrupt> device_interrupt =
        device.pending_interrupt();
      if (device_interrupt &&
          (!pending || device_interrupt->priority > pending->interrupt.priority)) {
        pending = InterruptRequest{ *device_interrupt, source };
      }
      ++source;
    };
    std::apply([&merge](const auto&... device) { (merge(device), ...); },
               devices_);
    return pending;
  }

  void tick()
  {
    std::apply([](auto&... device) { (device.tick(), ...); }, devices_);
  }

  void clear_interrupt() noexcept { pending_interrupt_.reset(); }

  void acknowledge_interrupt(const std::size_t source)
  {
    if (source == 0) {
      pending_interrupt_.reset();
      return;
    }

    std::size_t index = 1;
    const auto acknowledge = [source, &index](auto& device) {
      if (index == source) {
        if constexpr (requires { device.acknowledge_interrupt(); }) {
          device.acknowledge_interrupt();
        }
      }
      ++index;
    };
    std::apply([&acknowledge](auto&... device) { (acknowledge(device), ...); },
               devices_);
  }

  template<class Device>
  [[nodiscard]] Device& device() noexcept
  {
    return std::get<Device>(devices_);
  }

  template<class Device>
  [[nodiscard]] const Device& device() const noexcept
  {
    return std::get<Device>(devices_);
  }

  void attach_psw(std::uint16_t* psw) noexcept { psw_ = psw; }

  [[nodiscard]] RamT& ram() noexcept { return ram_; }
  [[nodiscard]] const RamT& ram() const noexcept { return ram_; }
  [[nodiscard]] std::size_t size() const noexcept { return ram_.size(); }

  [[nodiscard]] bool bus_error() const noexcept { return bus_error_; }
  void clear_bus_error() const noexcept { bus_error_ = false; }

  void set_access_logger(void* context, const BusAccessLogger logger) noexcept
  {
    access_context_ = context;
    access_logger_ = logger;
  }

  void clear_access_logger() noexcept
  {
    access_context_ = nullptr;
    access_logger_ = nullptr;
  }

  void log_access(std::uint16_t address,
                  std::uint16_t value,
                  bool write,
                  bool byte) const
  {
    if (access_logger_ != nullptr && address >= io_base) {
      access_logger_(access_context_,
                     BusAccessEvent{ address, value, write, byte });
    }
  }

  [[nodiscard]] std::uint16_t read_word(const std::uint16_t address) const
  {
    if (address == 0177776) {
      return psw_ != nullptr ? *psw_ : psw_storage_;
    }
    if (address == 0177777) {
      return static_cast<std::uint16_t>(
        (psw_ != nullptr ? *psw_ : psw_storage_) >> 8);
    }
    if (address < ram_.size()) {
      if ((address & 1U) != 0U ||
          static_cast<std::size_t>(address) + 1 >= ram_.size()) {
        bus_error_ = true;
        return 0;
      }
      return static_cast<std::uint16_t>(ram_[address] |
                                        (ram_[address + 1] << 8));
    }

    if (address >= io_base) {
      std::uint16_t value = 0;
      const bool hit = visit_io_read(
        address,
        [&value](const auto& device, std::uint16_t offset) {
          value = device.read_word(offset);
        });
      if (!hit) {
        bus_error_ = true;
      }
      log_access(address, value, false, false);
      return value;
    }

    bus_error_ = true;
    return 0;
  }

  void write_word(const std::uint16_t address, const std::uint16_t value)
  {
    if (address == 0177776) {
      (psw_ != nullptr ? *psw_ : psw_storage_) = value;
      return;
    }
    if (address == 0177777) {
      std::uint16_t& psw = psw_ != nullptr ? *psw_ : psw_storage_;
      psw = static_cast<std::uint16_t>((psw & 0x00ff) | (value << 8));
      return;
    }
    if (address < ram_.size()) {
      if ((address & 1U) != 0U ||
          static_cast<std::size_t>(address) + 1 >= ram_.size()) {
        bus_error_ = true;
        return;
      }
      ram_[address] = value & 0xff;
      ram_[address + 1] = (value >> 8) & 0xff;
      return;
    }

    if (address >= io_base) {
      const bool hit = visit_io_write(
        address,
        [value](auto& device, std::uint16_t offset) {
          device.write_word(offset, value);
        });
      if (!hit) {
        bus_error_ = true;
      }
      log_access(address, value, true, false);
      return;
    }

    bus_error_ = true;
  }

  [[nodiscard]] std::uint8_t read_byte(const std::uint16_t address) const
  {
    if (address == 0177776) {
      return static_cast<std::uint8_t>(
        (psw_ != nullptr ? *psw_ : psw_storage_) & 0xff);
    }
    if (address == 0177777) {
      return static_cast<std::uint8_t>(
        (psw_ != nullptr ? *psw_ : psw_storage_) >> 8);
    }
    if (address < ram_.size()) {
      return ram_[address];
    }

    if (address >= io_base) {
      std::uint8_t value = 0;
      const bool hit = visit_io_read(
        address,
        [&value](const auto& device, std::uint16_t offset) {
          value = device.read_byte(offset);
        });
      if (!hit) {
        bus_error_ = true;
      }
      log_access(address, value, false, true);
      return value;
    }

    bus_error_ = true;
    return 0;
  }

  void write_byte(const std::uint16_t address, const std::uint8_t value)
  {
    if (address == 0177776) {
      std::uint16_t& psw = psw_ != nullptr ? *psw_ : psw_storage_;
      psw = static_cast<std::uint16_t>((psw & 0xff00) | value);
      return;
    }
    if (address == 0177777) {
      std::uint16_t& psw = psw_ != nullptr ? *psw_ : psw_storage_;
      psw = static_cast<std::uint16_t>((psw & 0x00ff) | (value << 8));
      return;
    }
    if (address < ram_.size()) {
      ram_[address] = value;
      return;
    }

    if (address >= io_base) {
      const bool hit = visit_io_write(
        address,
        [value](auto& device, std::uint16_t offset) {
          device.write_byte(offset, value);
        });
      if (!hit) {
        bus_error_ = true;
      }
      log_access(address, value, true, true);
      return;
    }

    bus_error_ = true;
  }

private:
  template<class Device>
  void attach_device(Device& device)
  {
    if constexpr (requires { device.attach_bus(BusAccess{}); }) {
      device.attach_bus(make_bus_access());
    }
  }

  [[nodiscard]] BusAccess make_bus_access() noexcept
  {
    return BusAccess{ this, &BasicBus::read_callback, &BasicBus::write_callback };
  }

  [[nodiscard]] static std::uint16_t read_callback(const void* context,
                                                   const std::uint16_t address)
  {
    return static_cast<const BasicBus*>(context)->read_word(address);
  }

  static void write_callback(void* context,
                             const std::uint16_t address,
                             const std::uint16_t value)
  {
    static_cast<BasicBus*>(context)->write_word(address, value);
  }

  template<class Function>
  [[nodiscard]] bool visit_io_read(const std::uint16_t address,
                                   Function function) const
  {
    return std::apply(
      [&](const auto&... device) {
        return (read_hit(device, address, function) || ...);
      },
      devices_);
  }

  template<class Function>
  [[nodiscard]] bool visit_io_write(const std::uint16_t address,
                                    Function function)
  {
    return std::apply(
      [&](auto&... device) {
        return (write_hit(device, address, function) || ...);
      },
      devices_);
  }

  template<class Device, class Function>
  [[nodiscard]] static bool read_hit(const Device& device,
                                     const std::uint16_t address,
                                     Function& function)
  {
    if (address < Device::base ||
        static_cast<std::uint32_t>(address - Device::base) >= Device::size) {
      return false;
    }
    function(device, static_cast<std::uint16_t>(address - Device::base));
    return true;
  }

  template<class Device, class Function>
  [[nodiscard]] static bool write_hit(Device& device,
                                      const std::uint16_t address,
                                      Function& function)
  {
    if (address < Device::base ||
        static_cast<std::uint32_t>(address - Device::base) >= Device::size) {
      return false;
    }
    function(device, static_cast<std::uint16_t>(address - Device::base));
    return true;
  }

  RamT ram_{};
  std::tuple<Devices...> devices_{};
  std::optional<Interrupt> pending_interrupt_{};
  std::uint16_t* psw_ = nullptr;
  std::uint16_t psw_storage_ = 0;
  void* access_context_ = nullptr;
  BusAccessLogger access_logger_ = nullptr;
  mutable bool bus_error_ = false;
};

// Production bus. The fixed device tuple is the complete attached device set.
using Bus = BasicBus<Devices::KE11A, Devices::KL11, Devices::KW11L, Devices::RF11,
                        Devices::SwitchRegister>;
using MemoryT = Bus;

} // namespace Types

#endif
