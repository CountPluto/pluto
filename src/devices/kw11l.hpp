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
#ifndef ICE_PDP_KW11L_H
#define ICE_PDP_KW11L_H

#include "../interrupt.hpp"

#include <cstdint>
#include <optional>

namespace Devices {

// KW11-L line-frequency clock.
//
// LKS 177546: bit 7 monitor/done, bit 6 interrupt enable. Vector 100, BR6.
class KW11L
{
public:
  static constexpr std::uint16_t base = 0177546;
  static constexpr std::uint16_t size = 2;
  static constexpr std::uint16_t interrupt_vector = 0000100;
  static constexpr std::uint8_t priority = 6;
  static constexpr std::uint32_t default_period = 1024;

  void set_period(const std::uint32_t period) noexcept
  {
    period_ = period == 0 ? 1 : period;
  }

  void reset() noexcept
  {
    monitor_ = true; // SIMH initializes KW11-L DONE set
    interrupt_enable_ = false;
    irq_ = false;
    counter_ = 0;
  }

  void tick()
  {
    if (++counter_ < period_) {
      return;
    }
    counter_ = 0;
    monitor_ = true;
    if (interrupt_enable_) {
      irq_ = true;
    }
  }

  [[nodiscard]] std::optional<Types::Interrupt> pending_interrupt() const
  {
    if (irq_) {
      return Types::Interrupt{ interrupt_vector, priority };
    }
    return std::nullopt;
  }

  // Acknowledge the interrupt request but leave DONE set. On an 11/20 the
  // program clears DONE by writing bit 7 as zero.
  void acknowledge_interrupt() noexcept { irq_ = false; }

  [[nodiscard]] std::uint16_t read_word(const std::uint16_t offset) const
  {
    if (offset != 0) {
      return 0;
    }
    std::uint16_t value = 0;
    if (monitor_) {
      value |= 0x0080;
    }
    if (interrupt_enable_) {
      value |= 0x0040;
    }
    return value;
  }

  [[nodiscard]] std::uint8_t read_byte(const std::uint16_t offset) const
  {
    return static_cast<std::uint8_t>(read_word(offset & ~1U) & 0xff);
  }

  void write_word(const std::uint16_t offset, const std::uint16_t value)
  {
    if (offset != 0) {
      return;
    }
    interrupt_enable_ = (value & 0x0040) != 0;
    if ((value & 0x0080) == 0) {
      monitor_ = false;
    }
    if (!interrupt_enable_) {
      irq_ = false;
    } else if (monitor_) {
      irq_ = true;
    }
  }

  void write_byte(const std::uint16_t offset, const std::uint8_t value)
  {
    write_word(offset & ~1U, value);
  }

private:
  std::uint32_t period_ = default_period;
  std::uint32_t counter_ = 0;
  bool monitor_ = true;
  bool interrupt_enable_ = false;
  bool irq_ = false;
};

} // namespace Devices

#endif
