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
// Phase 0 deliberately keeps the instruction layer on the RAM side of the
// bus. The Bus owns the memory image; the CPU fetches through the Bus and
// instruction functions receive the RAM array. Phase 1 will move the
// instruction layer onto the Bus so device registers in the I/O page can
// intercept reads and writes.
struct pdp11
{
  Types::RegistersT registers{};
  Types::Bus unibus;

  bool halted = false;
  bool waiting = false;
  bool faulted = false;

  void reset();
  bool step();
  std::uint64_t run(std::uint64_t max_steps);

private:
  bool execute(std::uint16_t instruction_word);
  bool fault();
};

#endif
