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
#ifndef ICE_PDP_KL11_H
#define ICE_PDP_KL11_H

#include "../interrupt.hpp"

#include <cstdint>
#include <optional>

namespace Devices {

// KL11 Teletype Control.
//
// TKS 177560, TKB 177562, TPS 177564, TPB 177566.
// Reader/punch vectors 060/064, BR4.
class KL11
{
public:
  static constexpr std::uint16_t base = 0177560;
  static constexpr std::uint16_t size = 8;
  static constexpr std::uint16_t reader_vector = 000060;
  static constexpr std::uint16_t punch_vector = 000064;
  static constexpr std::uint8_t priority = 4;

  using Input = std::optional<std::uint8_t> (*)();
  using Output = void (*)(std::uint8_t);
  using ContextInput = std::optional<std::uint8_t> (*)(void*);
  using ContextOutput = void (*)(void*, std::uint8_t);

  void attach(Input input, Output output) noexcept
  {
    input_ = input;
    output_ = output;
    context_input_ = nullptr;
    context_output_ = nullptr;
    context_ = nullptr;
  }

  void attach(ContextInput input, ContextOutput output, void* context) noexcept
  {
    context_input_ = input;
    context_output_ = output;
    context_ = context;
    input_ = nullptr;
    output_ = nullptr;
  }

  void reset() noexcept
  {
    rdr_buffer_ = 0;
    rdr_done_ = false;
    rdr_enable_ = false;
    rdr_interrupt_enable_ = false;
    rdr_irq_ = false;

    pun_buffer_ = 0;
    pun_ready_ = true;
    pun_interrupt_enable_ = false;
    maintenance_ = false;
    output_pending_ = 0;
    pun_irq_ = false;
  }

  void tick()
  {
    if (output_pending_ != 0 && --output_pending_ == 0) {
      pun_ready_ = true;
      if (pun_interrupt_enable_) {
        pun_irq_ = true;
      }
    }

    if ((context_input_ != nullptr || input_ != nullptr) && !rdr_done_) {
      const std::optional<std::uint8_t> byte =
        context_input_ != nullptr ? context_input_(context_) : input_();
      if (byte) {
        rdr_buffer_ = *byte;
        rdr_done_ = true;
        if (rdr_interrupt_enable_) {
          rdr_irq_ = true;
        }
      }
    }
  }

  [[nodiscard]] std::optional<Types::Interrupt> pending_interrupt() const
  {
    if (rdr_irq_) {
      return Types::Interrupt{ reader_vector, priority };
    }
    if (pun_irq_) {
      return Types::Interrupt{ punch_vector, priority };
    }
    return std::nullopt;
  }

  void acknowledge_interrupt() noexcept
  {
    if (rdr_irq_) {
      rdr_irq_ = false;
    } else {
      pun_irq_ = false;
    }
  }

  [[nodiscard]] std::uint16_t read_word(const std::uint16_t offset) const
  {
    switch (offset) {
      case 0:
        return reader_status();
      case 2:
        rdr_done_ = false;
        rdr_irq_ = false;
        return rdr_buffer_;
      case 4:
        return punch_status();
      case 6:
        return pun_buffer_;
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
    switch (offset & ~1U) {
      case 0:
        rdr_interrupt_enable_ = (value & 0x0040) != 0;
        rdr_enable_ = (value & 0x0001) != 0;
        if (!rdr_interrupt_enable_) {
          rdr_irq_ = false;
        } else if (rdr_done_) {
          rdr_irq_ = true;
        }
        break;
      case 4:
        pun_interrupt_enable_ = (value & 0x0040) != 0;
        maintenance_ = (value & 0x0004) != 0;
        if (!pun_interrupt_enable_) {
          pun_irq_ = false;
        } else if (pun_ready_) {
          pun_irq_ = true;
        }
        break;
      case 6:
        pun_buffer_ = static_cast<std::uint8_t>(value & 0xff);
        if (context_output_ != nullptr) {
          context_output_(context_, pun_buffer_);
        } else if (output_ != nullptr) {
          output_(pun_buffer_);
        }
        pun_ready_ = false;
        pun_irq_ = false;
        output_pending_ = 8;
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
  [[nodiscard]] std::uint16_t reader_status() const
  {
    std::uint16_t status = 0;
    if (rdr_done_) {
      status |= 0x0080;
    }
    if (rdr_interrupt_enable_) {
      status |= 0x0040;
    }
    return status;
  }

  [[nodiscard]] std::uint16_t punch_status() const
  {
    std::uint16_t status = 0;
    if (pun_ready_) {
      status |= 0x0080;
    }
    if (pun_interrupt_enable_) {
      status |= 0x0040;
    }
    return status;
  }

  Input input_ = nullptr;
  Output output_ = nullptr;
  ContextInput context_input_ = nullptr;
  ContextOutput context_output_ = nullptr;
  void* context_ = nullptr;

  mutable std::uint8_t rdr_buffer_ = 0;
  mutable bool rdr_done_ = false;
  bool rdr_enable_ = false;
  bool rdr_interrupt_enable_ = false;
  mutable bool rdr_irq_ = false;

  std::uint8_t pun_buffer_ = 0;
  bool pun_ready_ = true;
  bool pun_interrupt_enable_ = false;
  bool maintenance_ = false;
  std::uint8_t output_pending_ = 0;
  bool pun_irq_ = false;
};

} // namespace Devices

#endif
