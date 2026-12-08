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
#include "loader.hpp"

#include <cstdint>
#include <fstream>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

bool
parse_octal(const std::string& text, std::uint16_t& value)
{
  try {
    std::size_t used = 0;
    const unsigned long parsed = std::stoul(text, &used, 8);
    if (used != text.size() || parsed > 0xFFFFUL) {
      return false;
    }
    value = static_cast<std::uint16_t>(parsed);
    return true;
  } catch (const std::invalid_argument&) {
    return false;
  } catch (const std::out_of_range&) {
    return false;
  }
}

bool
store_word(pdp11& cpu,
           std::uint16_t address,
           std::uint16_t value,
           std::string& error)
{
  if (static_cast<std::size_t>(address) + 1 >= cpu.unibus.ram().size()) {
    error = "word load outside RAM";
    return false;
  }
  cpu.unibus.write_word(address, value);
  return true;
}

} // namespace

bool
load_binary(pdp11& cpu,
            const std::string& path,
            std::uint16_t address,
            std::string& error)
{
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    error = "cannot open " + path;
    return false;
  }

  std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)),
                                  std::istreambuf_iterator<char>());
  if (address > cpu.unibus.ram().size() ||
      bytes.size() > cpu.unibus.ram().size() - address) {
    error = "binary image does not fit in RAM";
    return false;
  }

  for (std::size_t i = 0; i < bytes.size(); ++i) {
    cpu.unibus.write_byte(
      static_cast<std::uint16_t>(address + i), bytes[i]);
  }
  return true;
}

bool
load_octal(pdp11& cpu,
           std::istream& input,
           std::uint16_t address,
           std::string& error)
{
  std::string token;

  while (input >> token) {
    if (!token.empty() && (token[0] == '#' || token[0] == ';')) {
      std::getline(input, token);
      continue;
    }

    if (token == "@") {
      if (!(input >> token)) {
        error = "missing address after @";
        return false;
      }
      if (!parse_octal(token, address)) {
        error = "invalid octal address: " + token;
        return false;
      }
      continue;
    }

    if (token[0] == '@') {
      if (!parse_octal(token.substr(1), address)) {
        error = "invalid octal address: " + token;
        return false;
      }
      continue;
    }

    if (token.back() == ':') {
      if (!parse_octal(token.substr(0, token.size() - 1), address)) {
        error = "invalid octal address: " + token;
        return false;
      }
      continue;
    }

    std::uint16_t value = 0;
    if (!parse_octal(token, value)) {
      error = "invalid octal word: " + token;
      return false;
    }
    if (!store_word(cpu, address, value, error)) {
      return false;
    }
    address = static_cast<std::uint16_t>(address + 2);
  }

  return true;
}
