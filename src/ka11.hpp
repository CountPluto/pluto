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
#ifndef ICE_PDP_KA11_H
#define ICE_PDP_KA11_H

#include "types.hpp"

#include <cstdint>

// KA11 CPU architecture.
//
// The Bus owns RAM and the fixed set of compile-time peripherals. The CPU
// fetches and executes through the Bus, so I/O-page device registers intercept
// reads and writes without a runtime device interface.
struct pdp11
{
  Types::RegistersT registers{};
  Types::Bus unibus;

  pdp11() { unibus.attach_psw(&registers[Types::status]); }

  bool halted = false;
  bool waiting = false;
  bool faulted = false;

  static constexpr std::uint16_t trap_vector = 000004;
  static constexpr std::uint16_t reserved_vector = 000010;
  static constexpr std::uint16_t trace_vector = 000014;

  void reset();
  bool step();
  std::uint64_t run(std::uint64_t max_steps);

private:
  bool execute(std::uint16_t instruction_word);
  bool accept_interrupt();
  bool trap(std::uint16_t vector);
  bool fault();
};

#endif
