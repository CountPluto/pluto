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
#ifndef ICE_PDP_SWITCH_REGISTER_H
#define ICE_PDP_SWITCH_REGISTER_H

#include "../interrupt.hpp"

#include <cstdint>
#include <optional>

namespace Devices {

// PDP-11/20 console switch register at 177570.
class SwitchRegister
{
public:
  static constexpr std::uint16_t base = 0177570;
  static constexpr std::uint16_t size = 2;

  void set_value(const std::uint16_t value) noexcept { value_ = value; }
  [[nodiscard]] std::uint16_t value() const noexcept { return value_; }

  void reset() noexcept {}
  void tick() noexcept {}

  [[nodiscard]] std::optional<Types::Interrupt> pending_interrupt() const
  {
    return std::nullopt;
  }

  [[nodiscard]] std::uint16_t read_word(const std::uint16_t offset) const
  {
    return offset == 0 ? value_ : 0;
  }

  [[nodiscard]] std::uint8_t read_byte(const std::uint16_t offset) const
  {
    return static_cast<std::uint8_t>(read_word(offset & ~1U) & 0xff);
  }

  void write_word(std::uint16_t, std::uint16_t) noexcept {}
  void write_byte(std::uint16_t, std::uint8_t) noexcept {}

private:
  std::uint16_t value_ = 0;
};

} // namespace Devices

#endif
