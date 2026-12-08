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

#include <array>
#include <cstdint>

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
using MemoryT = std::array<uint8_t, 56 * 1024>;

struct Bus
{
private:
  Types::MemoryT memory{};

public:
  void reset();
  [[nodiscard]] Types::MemoryT& ram() noexcept { return memory; }
  [[nodiscard]] const Types::MemoryT& ram() const noexcept { return memory; }

  uint16_t read_word(const uint16_t address) const;
  void write_word(const uint16_t address, const uint16_t value);
  uint8_t read_byte(const uint16_t address) const;
  void write_byte(const uint16_t address, const uint8_t value);
};
} // namespace Types ;

#endif