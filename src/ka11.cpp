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
  stopped = false;
}

void
pdp11::stop_at(const std::uint16_t address)
{
  stop_pc = address;
  stopped = false;
}

void
pdp11::add_watch(const std::uint16_t address, const bool word)
{
  if (watch_count_ >= max_watches || address >= unibus.size()) {
    return;
  }
  watches_[watch_count_++] = Watch{ address, word, 0 };
}

void
pdp11::watch_byte(const std::uint16_t address)
{
  add_watch(address, false);
}

void
pdp11::watch_word(const std::uint16_t address)
{
  add_watch(address, true);
}

void
pdp11::set_trace_io(const bool enabled)
{
  if (enabled) {
    unibus.set_access_logger(this, &pdp11::io_access_callback);
  } else {
    unibus.clear_access_logger();
  }
}

void
pdp11::set_debug_stream(std::FILE* stream) noexcept
{
  debug_stream_ = stream != nullptr ? stream : stderr;
}

void
pdp11::set_history(const bool enabled) noexcept
{
  history_enabled_ = enabled;
  history_position_ = 0;
  history_size_ = 0;
}

void
pdp11::record_history()
{
  if (!history_enabled_) {
    return;
  }
  history_[history_position_] = registers[program_counter];
  history_position_ = (history_position_ + 1) % history_capacity;
  if (history_size_ < history_capacity) {
    ++history_size_;
  }
}

void
pdp11::dump_history(std::FILE* stream, std::size_t count) const
{
  if (stream == nullptr || history_size_ == 0 || count == 0) {
    return;
  }
  if (count > history_size_) {
    count = history_size_;
  }
  std::fprintf(stream, "HISTORY (last %zu):\n", count);
  const std::size_t start =
    (history_position_ + history_capacity - count) % history_capacity;
  for (std::size_t i = 0; i < count; ++i) {
    std::fprintf(stream, "  %06o\n",
                 history_[(start + i) % history_capacity]);
  }
}

void
pdp11::snapshot_watches()
{
  for (std::size_t i = 0; i < watch_count_; ++i) {
    Watch& watch = watches_[i];
    watch.before = watch.word ? unibus.read_word(watch.address)
                              : unibus.read_byte(watch.address);
  }
}

void
pdp11::report_watch_changes()
{
  for (std::size_t i = 0; i < watch_count_; ++i) {
    const Watch& watch = watches_[i];
    const std::uint16_t after = watch.word ? unibus.read_word(watch.address)
                                           : unibus.read_byte(watch.address);
    if (after == watch.before) {
      continue;
    }
    std::fprintf(debug_stream_,
                 "WATCH %c %06o: %06o -> %06o  PC=%06o R0=%06o R1=%06o "
                 "R2=%06o PSW=%06o\n",
                 watch.word ? 'W' : 'B',
                 watch.address,
                 watch.before,
                 after,
                 registers[program_counter],
                 registers[0],
                 registers[1],
                 registers[2],
                 registers[status]);
  }
}

void
pdp11::io_access_callback(void* context,
                          const Types::BusAccessEvent& event)
{
  const auto* cpu = static_cast<const pdp11*>(context);
  std::fprintf(cpu->debug_stream_,
               "IO %c %06o %s %06o  PC=%06o R0=%06o R1=%06o R2=%06o "
               "PSW=%06o\n",
               event.byte ? 'B' : 'W',
               event.address,
               event.write ? "<-" : "->",
               event.value,
               cpu->registers[program_counter],
               cpu->registers[0],
               cpu->registers[1],
               cpu->registers[2],
               cpu->registers[status]);
}

bool
pdp11::trap(const std::uint16_t vector)
{
  const bool entered = Instructions::enter_trap(unibus, registers, vector);
  if (!entered || unibus.bus_error()) {
    unibus.clear_bus_error();
    return fault();
  }
  return true;
}

bool
pdp11::fault()
{
  faulted = true;
  halted = true;
  return false;
}

bool
pdp11::accept_interrupt()
{
  const std::optional<InterruptRequest> request = unibus.pending_interrupt();
  if (!request) {
    return false;
  }

  const std::uint8_t current_priority =
    static_cast<std::uint8_t>((registers[status] >> 5) & 0b111);
  if (request->interrupt.priority <= current_priority) {
    return false;
  }

  if (request->source == 0) {
    unibus.clear_interrupt();
  }
  unibus.acknowledge_interrupt(request->source);
  waiting = false;
  return trap(request->interrupt.vector);
}

bool
pdp11::step()
{
  if (halted || faulted || stopped) {
    return false;
  }

  if (stop_pc && registers[program_counter] == *stop_pc) {
    stopped = true;
    return false;
  }

  record_history();
  snapshot_watches();
  const auto finish = [this](const bool result) {
    report_watch_changes();
    return result;
  };

  unibus.tick();

  if (accept_interrupt()) {
    return finish(true);
  }
  if (halted || faulted) {
    return finish(false);
  }
  if (waiting) {
    return finish(false);
  }

  const std::uint16_t word = unibus.read_word(registers[program_counter]);
  if (unibus.bus_error()) {
    unibus.clear_bus_error();
    return finish(trap(trap_vector));
  }
  registers[program_counter] += 2;

  const bool executed = execute(word);
  if (unibus.bus_error()) {
    unibus.clear_bus_error();
    return finish(trap(trap_vector));
  }

  if (executed && !halted && !waiting && !faulted &&
      (registers[status] & 0b1'0000) != 0) {
    return finish(trap(trace_vector));
  }

  return finish(executed);
}

std::uint64_t
pdp11::run(std::uint64_t max_steps)
{
  std::uint64_t executed = 0;

  while (!halted && !faulted && !stopped && executed < max_steps) {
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
      Instructions::rti(unibus, registers, instruction);
      return true;
    }
    case 000003: { // BPT
      const Instructions::Instruction instruction = Instructions::extract(word);
      Instructions::trap_3(unibus, registers, instruction);
      return true;
    }
    case 000004: { // IOT
      const Instructions::Instruction instruction = Instructions::extract(word);
      Instructions::iot(unibus, registers, instruction);
      return true;
    }
    case 000005: // RESET
      unibus.reset_devices();
      return true;
    case 000006: // RTT is not part of the PDP-11/20 instruction set
      return trap(reserved_vector);
    default:
      break;
  }

  // EMT: 104000-104377
  if ((word & 0xFF00) == 0x8800) {
    const Instructions::Instruction instruction = Instructions::extract(word);
    Instructions::emt(unibus, registers, instruction);
    return true;
  }

  // TRAP: 104400-104777
  if ((word & 0xFF00) == 0x8900) {
    const Instructions::Instruction instruction = Instructions::extract(word);
    Instructions::trap(unibus, registers, instruction);
    return true;
  }

  const Instructions::Instruction instruction = Instructions::extract(word);

  // Branches are identified by the high byte. They share the same top-level
  // encoding group as single operand instructions, so handle them before the
  // normal single/double dispatch.
  switch (word >> 8) {
    case 0x01:
      Instructions::br(unibus, registers, instruction);
      return true;
    case 0x02:
      Instructions::bne(unibus, registers, instruction);
      return true;
    case 0x03:
      Instructions::beq(unibus, registers, instruction);
      return true;
    case 0x04:
      Instructions::bge(unibus, registers, instruction);
      return true;
    case 0x05:
      Instructions::blt(unibus, registers, instruction);
      return true;
    case 0x06:
      Instructions::bgt(unibus, registers, instruction);
      return true;
    case 0x07:
      Instructions::ble(unibus, registers, instruction);
      return true;
    case 0x80:
      Instructions::bpl(unibus, registers, instruction);
      return true;
    case 0x81:
      Instructions::bmi(unibus, registers, instruction);
      return true;
    case 0x82:
      Instructions::bhi(unibus, registers, instruction);
      return true;
    case 0x83:
      Instructions::blos(unibus, registers, instruction);
      return true;
    case 0x84:
      Instructions::bvc(unibus, registers, instruction);
      return true;
    case 0x85:
      Instructions::bvs(unibus, registers, instruction);
      return true;
    case 0x86:
      Instructions::bcc(unibus, registers, instruction);
      return true;
    case 0x87:
      Instructions::bcs(unibus, registers, instruction);
      return true;
    default:
      break;
  }

  // JMP: 000100-000177
  if ((word & 0xFFC0) == 0x0040) {
    Instructions::jmp(unibus, registers, instruction);
    return true;
  }

  // JSR: 004000-004777
  if ((word & 0xFE00) == 0x0800) {
    Instructions::jsr(unibus, registers, instruction);
    return true;
  }

  // RTS: 000200-000207
  if ((word & 0xFFF8) == 0x0080) {
    Instructions::rts(unibus, registers, instruction);
    return true;
  }

  // Condition-code operators: 000240-000277
  if ((word & 0xFFC0) == 0x0080) {
    switch (word) {
      case 000240: // NOP
        return true;
      case 000241:
        Instructions::clc(unibus, registers, instruction);
        return true;
      case 000242:
        Instructions::clv(unibus, registers, instruction);
        return true;
      case 000243:
        Instructions::clvc(unibus, registers, instruction);
        return true;
      case 000244:
        Instructions::clz(unibus, registers, instruction);
        return true;
      case 000250:
        Instructions::cln(unibus, registers, instruction);
        return true;
      case 000257:
        Instructions::clcc(unibus, registers, instruction);
        return true;
      case 000260: // NOP
        return true;
      case 000261:
        Instructions::sec(unibus, registers, instruction);
        return true;
      case 000262:
        Instructions::sev(unibus, registers, instruction);
        return true;
      case 000264:
        Instructions::sez(unibus, registers, instruction);
        return true;
      case 000270:
        Instructions::sen(unibus, registers, instruction);
        return true;
      case 000277:
        Instructions::secc(unibus, registers, instruction);
        return true;
      default:
        return trap(trap_vector);
    }
  }

  if (instruction.is_double) {
    switch (instruction.opcode) {
      case 001:
      case 011:
        Instructions::mov(unibus, registers, instruction);
        return true;
      case 002:
      case 012:
        Instructions::cmp(unibus, registers, instruction);
        return true;
      case 003:
      case 013:
        Instructions::bit(unibus, registers, instruction);
        return true;
      case 004:
      case 014:
        Instructions::bic(unibus, registers, instruction);
        return true;
      case 005:
      case 015:
        Instructions::bis(unibus, registers, instruction);
        return true;
      case 006:
        Instructions::add(unibus, registers, instruction);
        return true;
      case 016:
        Instructions::sub(unibus, registers, instruction);
        return true;
      default:
        // Includes CMPB (012), which is not part of this ISA subset.
        return trap(trap_vector);
    }
  }

  switch (instruction.opcode) {
    case 003:
      Instructions::swab(unibus, registers, instruction);
      return true;
    case 050:
      Instructions::clr(unibus, registers, instruction);
      return true;
    case 051:
      Instructions::com(unibus, registers, instruction);
      return true;
    case 052:
      Instructions::inc(unibus, registers, instruction);
      return true;
    case 053:
      Instructions::dec(unibus, registers, instruction);
      return true;
    case 054:
      Instructions::neg(unibus, registers, instruction);
      return true;
    case 055:
      Instructions::adc(unibus, registers, instruction);
      return true;
    case 056:
      Instructions::sbc(unibus, registers, instruction);
      return true;
    case 057:
      Instructions::tst(unibus, registers, instruction);
      return true;
    case 060:
      Instructions::ror(unibus, registers, instruction);
      return true;
    case 061:
      Instructions::rol(unibus, registers, instruction);
      return true;
    case 062:
      Instructions::asr(unibus, registers, instruction);
      return true;
    case 063:
      Instructions::asl(unibus, registers, instruction);
      return true;
    default:
      return trap(trap_vector);
  }
}
