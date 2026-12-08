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
#include "utilities.hpp"
#include <cstdint>

uint16_t
read_word(const Types::MemoryT& memory, const uint16_t address)
{
  return memory.read_word(address);
}

void
write_word(Types::MemoryT& memory, const uint16_t address, const uint16_t value)
{
  memory.write_word(address, value);
}

uint8_t
read_byte(const Types::MemoryT& memory, const uint16_t address)
{
  return memory.read_byte(address);
}

void
write_byte(Types::MemoryT& memory, const uint16_t address, const uint8_t value)
{
  memory.write_byte(address, value);
}
