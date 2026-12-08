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
#ifndef ICE_PDP_BUS_ACCESS_H
#define ICE_PDP_BUS_ACCESS_H

#include <cstdint>

// Non-virtual DMA access for fixed devices. The Bus attaches this to devices
// that need to read or write memory (for example the RF11 disk controller).
struct BusAccess
{
  void* context = nullptr;
  std::uint16_t (*read_word)(const void*, std::uint16_t) = nullptr;
  void (*write_word)(void*, std::uint16_t, std::uint16_t) = nullptr;
};

#endif
