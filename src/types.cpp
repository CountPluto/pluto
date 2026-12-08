#include "types.hpp"
#include "utilities.hpp"
#include <cstdint>

void
Types::Bus::reset()
{
  memory.fill(0);
}

uint16_t
Types::Bus::read_word(const uint16_t address) const
{
  return ::read_word(this->memory, address);
}

uint8_t
Types::Bus::read_byte(const uint16_t address) const
{
  return ::read_byte(this->memory, address);
}

void
Types::Bus::write_word(const uint16_t address, const uint16_t value)
{
  ::write_word(this->memory, address, value);
}

void
Types::Bus::write_byte(const uint16_t address, const uint8_t value)
{
  ::write_byte(this->memory, address, value);
}
