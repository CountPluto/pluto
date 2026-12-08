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
#include "instructions.hpp"

using namespace Instructions;
using namespace Types;

static void
set_status(StatusRegister status, uint16_t value, bool is_byte)
{
  // The 11/20 leaves V unchanged in SWAB.
  status.unset_carry();
  (value & 0x00ff) == 0 ? status.set_zero() : status.unset_zero();
  uint8_t lower = value & 0xff;
  if (lower >> 7) {
    status.set_negative();
  } else {
    status.unset_negative();
  }
}

void
Instructions::swab(MemoryT& memory,
                   RegistersT& registers,
                   Instruction instruction)
{
  uint16_t reg_index = instruction.destination[0];
  bool is_byte = instruction.dest_type == DestinationType::Byte;
  Instructions::Mode mode = instruction.mode[0];
  StatusRegister state(registers[Registers::status]);
  Operand operand =
    resolve_operand(memory, registers, reg_index, mode, is_byte);

  uint16_t value = read_operand(memory, registers, operand, is_byte);
  uint8_t lower;
  lower = value & 0xff;
  value >>= 8;
  value = value | (lower << 8);
  write_operand(memory, registers, operand, value, is_byte);

  set_status(state, value, is_byte);
}