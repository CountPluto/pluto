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
#ifndef ICE_PDP_RF11_H
#define ICE_PDP_RF11_H

#include "../bus_access.hpp"
#include "../interrupt.hpp"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace Devices {

// RF11/RS11 DECdisk controller.
//
// One RS11 contains 128 tracks x 2048 words. The image is raw little-endian
// word data, matching s1s2unix_rf.img (262144 words = 524288 bytes).
class RF11
{
public:
  static constexpr std::uint16_t base = 0177460;
  static constexpr std::uint16_t size = 16;
  static constexpr std::uint16_t interrupt_vector = 0000204;
  static constexpr std::uint8_t priority = 5;

  void attach_bus(const BusAccess access) noexcept { bus_ = access; }

  void set_image(std::vector<std::uint8_t> image) noexcept
  {
    image_ = std::move(image);
  }

  [[nodiscard]] const std::vector<std::uint8_t>& image() const noexcept
  {
    return image_;
  }

  void reset() noexcept { reset_control(); }

  void tick() noexcept {}

  [[nodiscard]] std::optional<Types::Interrupt> pending_interrupt() const
  {
    if (interrupt_pending_) {
      return Types::Interrupt{ interrupt_vector, priority };
    }
    return std::nullopt;
  }

  void acknowledge_interrupt() noexcept { interrupt_pending_ = false; }

  [[nodiscard]] std::uint16_t read_word(const std::uint16_t offset) const
  {
    switch (offset) {
      case 0:
        return status();
      case 2:
        return wc_;
      case 4:
        return cma_;
      case 6:
        return dar_;
      case 8:
        return dae_;
      case 10:
        return dbr_;
      case 12:
        return ma_;
      case 14:
        return ads_;
      default:
        return 0;
    }
  }

  [[nodiscard]] std::uint8_t read_byte(const std::uint16_t offset) const
  {
    return static_cast<std::uint8_t>(read_word(offset & ~1U) & 0xff);
  }

  void write_word(const std::uint16_t offset, const std::uint16_t value)
  {
    switch (offset) {
      case 0:
        write_dcs(value);
        break;
      case 2:
        wc_ = value;
        break;
      case 4:
        cma_ = value;
        break;
      case 6:
        dar_ = value;
        break;
      case 8:
        dae_ = value;
        break;
      case 10:
        dbr_ = value;
        break;
      case 12:
        ma_ = value;
        break;
      case 14:
        ads_ = value;
        break;
      default:
        break;
    }
  }

  void write_byte(const std::uint16_t offset, const std::uint8_t value)
  {
    write_word(offset & ~1U, value);
  }

private:
  [[nodiscard]] std::uint16_t status() const
  {
    std::uint16_t value = 0;
    if (error_) {
      value |= 0x8000;
    }
    if (freeze_) {
      value |= 0x4000;
    }
    if (wce_) {
      value |= 0x2000;
    }
    if (dpe_) {
      value |= 0x1000;
    }
    if (ned_) {
      value |= 0x0800;
    }
    if (wlo_) {
      value |= 0x0400;
    }
    if (mxf_) {
      value |= 0x0200;
    }
    if (ready_) {
      value |= 0x0080;
    }
    if (interrupt_enable_) {
      value |= 0x0040;
    }
    value |= static_cast<std::uint16_t>((xm_ & 3U) << 4);
    if (maintenance_) {
      value |= 0x0008;
    }
    value |= static_cast<std::uint16_t>((function_ & 3U) << 1);
    return value;
  }

  void reset_control() noexcept
  {
    wc_ = 0;
    cma_ = 0;
    dar_ = 0;
    dae_ = 0;
    dbr_ = 0;
    ma_ = 0;
    ads_ = 0;
    function_ = 0;
    xm_ = 0;
    maintenance_ = false;
    interrupt_enable_ = false;
    ready_ = true;
    error_ = false;
    freeze_ = false;
    wce_ = false;
    dpe_ = false;
    ned_ = false;
    wlo_ = false;
    mxf_ = false;
    interrupt_pending_ = false;
  }

  void write_dcs(const std::uint16_t value)
  {
    if ((value & 0x0100) != 0) { // DISK CLEAR
      reset_control();
      return;
    }

    const bool old_interrupt_enable = interrupt_enable_;
    if ((value & 0x0040) == 0) {
      interrupt_pending_ = false;
    } else if (ready_ && !old_interrupt_enable) {
      interrupt_pending_ = true;
    }

    interrupt_enable_ = (value & 0x0040) != 0;
    xm_ = static_cast<std::uint8_t>((value >> 4) & 3U);
    maintenance_ = (value & 0x0008) != 0;
    function_ = static_cast<std::uint8_t>((value >> 1) & 3U);
    if ((value & 0x0001) != 0 && ready_ && function_ != 0) { // GO
      execute();
    }
  }

  [[nodiscard]] std::uint32_t disk_word() const
  {
    const std::uint32_t track =
      static_cast<std::uint32_t>((dae_ & 3U) << 5) | ((dar_ >> 11) & 0x1fU);
    return track * 2048U + (dar_ & 0x07ffU);
  }

  void advance_disk_address()
  {
    const std::uint32_t next = disk_word() + 1U;
    const std::uint32_t track = next / 2048U;
    dar_ = static_cast<std::uint16_t>(((track & 0x1fU) << 11) |
                                      (next & 0x07ffU));
    dae_ = static_cast<std::uint16_t>((dae_ & ~3U) |
                                      ((track >> 5) & 3U));
  }

  void set_error(const bool freeze = false)
  {
    error_ = true;
    if (freeze) {
      freeze_ = true;
    }
  }

  void execute()
  {
    if (function_ == 0) { // NOP
      ready_ = true;
      return;
    }

    ready_ = false;
    const std::uint32_t count = static_cast<std::uint16_t>(0U - wc_);

    for (std::uint32_t i = 0; i < count; ++i) {
      const std::uint32_t index = disk_word() * 2U;
      if (index + 1U >= image_.size()) {
        set_error();
        break;
      }

      wc_ = static_cast<std::uint16_t>(wc_ + 1U);

      if (function_ == 1) { // WRITE
        const std::uint16_t value = read_memory(cma_);
        image_[index] = static_cast<std::uint8_t>(value & 0xff);
        image_[index + 1U] = static_cast<std::uint8_t>((value >> 8) & 0xff);
      } else {
        const std::uint16_t value =
          static_cast<std::uint16_t>(image_[index] |
                                     (image_[index + 1U] << 8));
        if (function_ == 2) { // READ
          write_memory(cma_, value);
        } else if (function_ == 3) { // WRITE CHECK
          if (read_memory(cma_) != value) {
            wce_ = true;
            set_error();
            break;
          }
        }
      }

      cma_ = static_cast<std::uint16_t>(cma_ + 2U);
      advance_disk_address();
    }

    ready_ = true;
    if (interrupt_enable_) {
      interrupt_pending_ = true;
    }
  }

  [[nodiscard]] std::uint16_t read_memory(const std::uint16_t address) const
  {
    return bus_.read_word != nullptr ? bus_.read_word(bus_.context, address) : 0;
  }

  void write_memory(const std::uint16_t address, const std::uint16_t value)
  {
    if (bus_.write_word != nullptr) {
      bus_.write_word(bus_.context, address, value);
    }
  }

  BusAccess bus_{};
  std::vector<std::uint8_t> image_{};

  std::uint16_t wc_ = 0;
  std::uint16_t cma_ = 0;
  std::uint16_t dar_ = 0;
  std::uint16_t dae_ = 0;
  std::uint16_t dbr_ = 0;
  std::uint16_t ma_ = 0;
  std::uint16_t ads_ = 0;

  std::uint8_t function_ = 0;
  std::uint8_t xm_ = 0;
  bool maintenance_ = false;
  bool interrupt_enable_ = false;
  bool ready_ = true;
  bool error_ = false;
  bool freeze_ = false;
  bool wce_ = false;
  bool dpe_ = false;
  bool ned_ = false;
  bool wlo_ = false;
  bool mxf_ = false;
  mutable bool interrupt_pending_ = false;
};

} // namespace Devices

#endif
