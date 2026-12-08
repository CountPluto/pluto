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
#ifndef ICE_PDP_LOADER_H
#define ICE_PDP_LOADER_H

#include "ka11.hpp"

#include <cstdint>
#include <iosfwd>
#include <string>

// Load a raw little-endian byte image at `address`.
bool load_binary(pdp11& cpu,
                 const std::string& path,
                 std::uint16_t address,
                 std::string& error);

// Load an octal text image. Supported syntax:
//   @01000          set load address
//   01000:          set load address
//   012700 000001   octal words, loaded sequentially
//   # or ;          comment to end of line
bool load_octal(pdp11& cpu,
                std::istream& input,
                std::uint16_t address,
                std::string& error);

#endif
