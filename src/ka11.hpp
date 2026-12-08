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

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>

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
  bool stopped = false;

  std::optional<std::uint16_t> stop_pc;

  void stop_at(std::uint16_t address);
  void watch_byte(std::uint16_t address);
  void watch_word(std::uint16_t address);
  void set_trace_io(bool enabled);
  void set_history(bool enabled) noexcept;
  void dump_history(std::FILE* stream, std::size_t count) const;
  void set_debug_stream(std::FILE* stream) noexcept;

  static constexpr std::uint16_t trap_vector = 000004;
  static constexpr std::uint16_t reserved_vector = 000010;
  static constexpr std::uint16_t trace_vector = 000014;

  void reset();
  bool step();
  std::uint64_t run(std::uint64_t max_steps);

private:
  struct Watch
  {
    std::uint16_t address;
    bool word;
    std::uint16_t before;
  };

  static constexpr std::size_t max_watches = 16;
  std::array<Watch, max_watches> watches_{};
  std::size_t watch_count_ = 0;
  std::FILE* debug_stream_ = stderr;
  static constexpr std::size_t history_capacity = 1024;
  std::array<std::uint16_t, history_capacity> history_{};
  std::size_t history_position_ = 0;
  std::size_t history_size_ = 0;
  bool history_enabled_ = false;

  void record_history();
  void snapshot_watches();
  void report_watch_changes();
  void add_watch(std::uint16_t address, bool word);
  static void io_access_callback(void* context,
                                 const Types::BusAccessEvent& event);

  bool execute(std::uint16_t instruction_word);
  bool accept_interrupt();
  bool trap(std::uint16_t vector);
  bool fault();
};

#endif
