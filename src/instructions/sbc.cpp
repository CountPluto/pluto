#include "../utilities.hpp"
#include "instructions.hpp"

using namespace Instructions;
using namespace Types;

static void
set_status(StatusRegister status,
           uint16_t old_value,
           uint16_t result,
           bool old_carry,
           bool is_byte)
{
  status.set_negative_zero(result, is_byte);
  if (is_byte) {
    const uint8_t old_byte = static_cast<uint8_t>(old_value);
    (old_carry && old_byte == 0177) ? status.set_overflow()
                                    : status.unset_overflow();
    (old_carry && old_byte == 0377) ? status.set_carry()
                                    : status.unset_carry();
  } else {
    (old_carry && old_value == 077777) ? status.set_overflow()
                                       : status.unset_overflow();
    (old_carry && old_value == 0177777) ? status.set_carry()
                                        : status.unset_carry();
  }
}

void
Instructions::sbc(MemoryT& memory,
                  RegistersT& registers,
                  Instruction instruction)
{
  const uint16_t reg_index = instruction.destination[0];
  const bool is_byte = instruction.dest_type == DestinationType::Byte;
  const Mode mode = instruction.mode[0];
  StatusRegister state(registers[Registers::status]);
  const Operand operand =
    resolve_operand(memory, registers, reg_index, mode, is_byte);

  const uint16_t old_value =
    read_operand(memory, registers, operand, is_byte);
  const bool old_carry = state.get_carry();
  const uint16_t result = old_carry ? old_value - 1 : old_value;

  write_operand(memory, registers, operand, result, is_byte);
  set_status(state, old_value, result, old_carry, is_byte);
}
