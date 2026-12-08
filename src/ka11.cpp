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

#include "ka11.hpp"
#include "instructions/instructions.hpp"
#include "utilities.hpp"

#include <cstdint>

using namespace Types;

void
pdp11::reset()
{
  registers.fill(0);
  unibus.reset();
  halted = false;
  waiting = false;
  faulted = false;
}

bool
pdp11::fault()
{
  faulted = true;
  halted = true;
  return false;
}

bool
pdp11::step()
{
  if (halted || waiting || faulted) {
    return false;
  }

  const std::uint16_t word = unibus.read_word(registers[program_counter]);
  registers[program_counter] += 2;

  return execute(word);
}

std::uint64_t
pdp11::run(std::uint64_t max_steps)
{
  std::uint64_t executed = 0;

  while (!halted && !waiting && !faulted && executed < max_steps) {
    if (!step()) {
      break;
    }
    ++executed;
  }

  return executed;
}

bool
pdp11::execute(std::uint16_t word)
{
  // Instructions outside the normal single/double operand groups must be
  // decoded first. extract() alone cannot distinguish them from single
  // operand instructions.
  switch (word) {
    case 000000: // HALT
      halted = true;
      return false;
    case 000001: // WAIT
      waiting = true;
      return false;
    case 000002: { // RTI
      const Instructions::Instruction instruction = Instructions::extract(word);
      Instructions::rti(unibus.ram(), registers, instruction);
      return true;
    }
    case 000003: { // BPT
      const Instructions::Instruction instruction = Instructions::extract(word);
      Instructions::trap_3(unibus.ram(), registers, instruction);
      return true;
    }
    case 000004: { // IOT
      const Instructions::Instruction instruction = Instructions::extract(word);
      Instructions::iot(unibus.ram(), registers, instruction);
      return true;
    }
    case 000005: // RESET
      return true;
    case 000006: // RTT is not part of the PDP-11/20 instruction set
      return fault();
    default:
      break;
  }

  // EMT: 104000-104377
  if ((word & 0xFF00) == 0x8800) {
    const Instructions::Instruction instruction = Instructions::extract(word);
    Instructions::emt(unibus.ram(), registers, instruction);
    return true;
  }

  // TRAP: 104400-104777
  if ((word & 0xFF00) == 0x8900) {
    const Instructions::Instruction instruction = Instructions::extract(word);
    Instructions::trap(unibus.ram(), registers, instruction);
    return true;
  }

  const Instructions::Instruction instruction = Instructions::extract(word);

  // Branches are identified by the high byte. They share the same top-level
  // encoding group as single operand instructions, so handle them before the
  // normal single/double dispatch.
  switch (word >> 8) {
    case 0x01:
      Instructions::br(unibus.ram(), registers, instruction);
      return true;
    case 0x02:
      Instructions::bne(unibus.ram(), registers, instruction);
      return true;
    case 0x03:
      Instructions::beq(unibus.ram(), registers, instruction);
      return true;
    case 0x04:
      Instructions::bge(unibus.ram(), registers, instruction);
      return true;
    case 0x05:
      Instructions::blt(unibus.ram(), registers, instruction);
      return true;
    case 0x06:
      Instructions::bgt(unibus.ram(), registers, instruction);
      return true;
    case 0x07:
      Instructions::ble(unibus.ram(), registers, instruction);
      return true;
    case 0x80:
      Instructions::bpl(unibus.ram(), registers, instruction);
      return true;
    case 0x81:
      Instructions::bmi(unibus.ram(), registers, instruction);
      return true;
    case 0x82:
      Instructions::bhi(unibus.ram(), registers, instruction);
      return true;
    case 0x83:
      Instructions::blos(unibus.ram(), registers, instruction);
      return true;
    case 0x84:
      Instructions::bvc(unibus.ram(), registers, instruction);
      return true;
    case 0x85:
      Instructions::bvs(unibus.ram(), registers, instruction);
      return true;
    case 0x86:
      Instructions::bcc(unibus.ram(), registers, instruction);
      return true;
    case 0x87:
      Instructions::bcs(unibus.ram(), registers, instruction);
      return true;
    default:
      break;
  }

  // JMP: 000100-000177
  if ((word & 0xFFC0) == 0x0040) {
    Instructions::jmp(unibus.ram(), registers, instruction);
    return true;
  }

  // JSR: 004000-004777
  if ((word & 0xFE00) == 0x0800) {
    Instructions::jsr(unibus.ram(), registers, instruction);
    return true;
  }

  // RTS: 000200-000207
  if ((word & 0xFFF8) == 0x0080) {
    Instructions::rts(unibus.ram(), registers, instruction);
    return true;
  }

  // Condition-code operators: 000240-000277
  if ((word & 0xFFC0) == 0x0080) {
    switch (word) {
      case 000240: // NOP
        return true;
      case 000241:
        Instructions::clc(unibus.ram(), registers, instruction);
        return true;
      case 000242:
        Instructions::clv(unibus.ram(), registers, instruction);
        return true;
      case 000243:
        Instructions::clvc(unibus.ram(), registers, instruction);
        return true;
      case 000244:
        Instructions::clz(unibus.ram(), registers, instruction);
        return true;
      case 000250:
        Instructions::cln(unibus.ram(), registers, instruction);
        return true;
      case 000257:
        Instructions::clcc(unibus.ram(), registers, instruction);
        return true;
      case 000260: // NOP
        return true;
      case 000261:
        Instructions::sec(unibus.ram(), registers, instruction);
        return true;
      case 000262:
        Instructions::sev(unibus.ram(), registers, instruction);
        return true;
      case 000264:
        Instructions::sez(unibus.ram(), registers, instruction);
        return true;
      case 000270:
        Instructions::sen(unibus.ram(), registers, instruction);
        return true;
      case 000277:
        Instructions::secc(unibus.ram(), registers, instruction);
        return true;
      default:
        return fault();
    }
  }

  if (instruction.is_double) {
    switch (instruction.opcode) {
      case 001:
      case 011:
        Instructions::mov(unibus.ram(), registers, instruction);
        return true;
      case 002:
        Instructions::cmp(unibus.ram(), registers, instruction);
        return true;
      case 003:
      case 013:
        Instructions::bit(unibus.ram(), registers, instruction);
        return true;
      case 004:
      case 014:
        Instructions::bic(unibus.ram(), registers, instruction);
        return true;
      case 005:
      case 015:
        Instructions::bis(unibus.ram(), registers, instruction);
        return true;
      case 006:
        Instructions::add(unibus.ram(), registers, instruction);
        return true;
      case 016:
        Instructions::sub(unibus.ram(), registers, instruction);
        return true;
      default:
        // Includes CMPB (012), which is not part of this ISA subset.
        return fault();
    }
  }

  switch (instruction.opcode) {
    case 003:
      Instructions::swab(unibus.ram(), registers, instruction);
      return true;
    case 050:
      Instructions::clr(unibus.ram(), registers, instruction);
      return true;
    case 051:
      Instructions::com(unibus.ram(), registers, instruction);
      return true;
    case 052:
      Instructions::inc(unibus.ram(), registers, instruction);
      return true;
    case 053:
      Instructions::dec(unibus.ram(), registers, instruction);
      return true;
    case 054:
      Instructions::neg(unibus.ram(), registers, instruction);
      return true;
    case 055:
      Instructions::adc(unibus.ram(), registers, instruction);
      return true;
    case 056:
      Instructions::sbc(unibus.ram(), registers, instruction);
      return true;
    case 057:
      Instructions::tst(unibus.ram(), registers, instruction);
      return true;
    case 060:
      Instructions::ror(unibus.ram(), registers, instruction);
      return true;
    case 061:
      Instructions::rol(unibus.ram(), registers, instruction);
      return true;
    case 062:
      Instructions::asr(unibus.ram(), registers, instruction);
      return true;
    case 063:
      Instructions::asl(unibus.ram(), registers, instruction);
      return true;
    default:
      return fault();
  }
}
