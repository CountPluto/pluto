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
#include "devices/kl11.hpp"
#include "ka11.hpp"
#include "loader.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <optional>
#include <poll.h>
#include <thread>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

std::optional<std::uint8_t>
terminal_input()
{
  pollfd descriptor{ STDIN_FILENO, POLLIN, 0 };
  if (poll(&descriptor, 1, 0) <= 0 || (descriptor.revents & POLLIN) == 0) {
    return std::nullopt;
  }
  std::uint8_t byte = 0;
  if (read(STDIN_FILENO, &byte, 1) != 1) {
    return std::nullopt;
  }
  return byte;
}

void
terminal_output(std::uint8_t byte)
{
  std::fputc(byte, stdout);
  std::fflush(stdout);
}

void
usage(const char* program)
{
  std::printf(
    "usage: %s (--binary FILE | --octal FILE) [options]\n"
    "  --load ADDR    load address (octal, default 01000)\n"
    "  --pc ADDR      initial PC (octal, default: load address)\n"
    "  --steps N      maximum instructions (0 = unlimited, default)\n"
    "  --rf-image F   attach an RF11/RS11 raw disk image\n"
    "  --boot-rf      bootstrap from the RF image (track 120 -> 054000)\n"
    "  --trace        print each instruction before executing it\n"
    "  --trace-io     log I/O reads/writes with CPU state\n"
    "  --history      print the last 64 PCs on exit\n"
    "  --stop-at ADDR stop before executing the instruction at ADDR\n"
    "  --watch ADDR   watch one byte at ADDR for changes\n"
    "  --watch-word A watch one word at ADDR for changes\n"
    "  --dump         dump final registers and 16 words from --load\n"
    "  --dump-at ADDR dump from ADDR instead of --load\n"
    "  --dump-words N number of words to dump (default 16)\n"
    "  --help         show this message\n",
    program);
}

bool
parse_octal_arg(const char* text, std::uint16_t& value)
{
  try {
    std::size_t used = 0;
    const unsigned long parsed = std::stoul(text, &used, 8);
    if (used != std::strlen(text) || parsed > 0xFFFFUL) {
      return false;
    }
    value = static_cast<std::uint16_t>(parsed);
    return true;
  } catch (...) {
    return false;
  }
}

void
print_flags(std::uint16_t psw)
{
  std::printf("N=%d Z=%d V=%d C=%d",
              (psw >> 3) & 1,
              (psw >> 2) & 1,
              (psw >> 1) & 1,
              psw & 1);
}

void
print_trace(const pdp11& cpu)
{
  const std::uint16_t pc = cpu.registers[Types::program_counter];
  std::printf("PC=%06o PSW=%06o ", pc, cpu.registers[Types::status]);
  print_flags(cpu.registers[Types::status]);
  if (static_cast<std::size_t>(pc) + 1 < cpu.unibus.ram().size()) {
    std::printf(" word=%06o", cpu.unibus.read_word(pc));
  }
  std::printf("\n");
}

void
print_dump(const pdp11& cpu, std::uint16_t address, std::uint16_t words)
{
  const auto& r = cpu.registers;
  std::printf("R0=%06o R1=%06o R2=%06o R3=%06o R4=%06o R5=%06o "
              "SP=%06o PC=%06o PSW=%06o ",
              r[0],
              r[1],
              r[2],
              r[3],
              r[4],
              r[5],
              r[Types::stack_pointer],
              r[Types::program_counter],
              r[Types::status]);
  print_flags(r[Types::status]);
  std::printf("\n");

  const std::size_t ram_size = cpu.unibus.ram().size();
  for (std::uint16_t i = 0; i < words; ++i) {
    const std::size_t offset = static_cast<std::size_t>(address) + i * 2U;
    if (offset + 1 >= ram_size) {
      break;
    }
    std::printf("%06o: %06o\n",
                static_cast<std::uint16_t>(address + i * 2U),
                cpu.unibus.read_word(static_cast<std::uint16_t>(address + i * 2U)));
  }
}

} // namespace

int
main(int argc, char** argv)
{
  std::uint16_t load_address = 01000;
  std::uint16_t pc = 0;
  bool pc_set = false;
  std::uint64_t max_steps = 0; // 0 = unlimited
  bool trace = false;
  bool trace_io = false;
  bool history = false;
  bool dump = false;
  bool boot_rf = false;
  bool stop_set = false;
  bool dump_at_set = false;
  std::uint16_t stop_pc = 0;
  std::uint16_t dump_address = 0;
  std::uint16_t dump_words = 16;
  std::vector<std::uint16_t> watch_bytes;
  std::vector<std::uint16_t> watch_words;
  const char* binary_path = nullptr;
  const char* octal_path = nullptr;
  const char* rf_image_path = nullptr;

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--help" || arg == "-h") {
      usage(argv[0]);
      return 0;
    }
    if (arg == "--trace") {
      trace = true;
      continue;
    }
    if (arg == "--dump") {
      dump = true;
      continue;
    }
    if (arg == "--trace-io") {
      trace_io = true;
      continue;
    }
    if (arg == "--history") {
      history = true;
      continue;
    }
    if (arg == "--stop-at" && i + 1 < argc) {
      if (!parse_octal_arg(argv[++i], stop_pc)) {
        std::fprintf(stderr, "invalid --stop-at address\n");
        return 1;
      }
      stop_set = true;
      continue;
    }
    if (arg == "--watch" && i + 1 < argc) {
      std::uint16_t address = 0;
      if (!parse_octal_arg(argv[++i], address)) {
        std::fprintf(stderr, "invalid --watch address\n");
        return 1;
      }
      watch_bytes.push_back(address);
      continue;
    }
    if (arg == "--watch-word" && i + 1 < argc) {
      std::uint16_t address = 0;
      if (!parse_octal_arg(argv[++i], address)) {
        std::fprintf(stderr, "invalid --watch-word address\n");
        return 1;
      }
      watch_words.push_back(address);
      continue;
    }
    if (arg == "--dump-at" && i + 1 < argc) {
      if (!parse_octal_arg(argv[++i], dump_address)) {
        std::fprintf(stderr, "invalid --dump-at address\n");
        return 1;
      }
      dump_at_set = true;
      dump = true;
      continue;
    }
    if (arg == "--dump-words" && i + 1 < argc) {
      try {
        const unsigned long count = std::stoul(argv[++i], nullptr, 0);
        if (count > 0xffffUL) {
          throw std::out_of_range("dump words");
        }
        dump_words = static_cast<std::uint16_t>(count);
        dump = true;
      } catch (...) {
        std::fprintf(stderr, "invalid --dump-words value\n");
        return 1;
      }
      continue;
    }
    if (arg == "--boot-rf") {
      boot_rf = true;
      continue;
    }
    if (arg == "--rf-image" && i + 1 < argc) {
      rf_image_path = argv[++i];
      continue;
    }
    if (arg == "--binary" && i + 1 < argc) {
      binary_path = argv[++i];
      continue;
    }
    if (arg == "--octal" && i + 1 < argc) {
      octal_path = argv[++i];
      continue;
    }
    if (arg == "--load" && i + 1 < argc) {
      if (!parse_octal_arg(argv[++i], load_address)) {
        std::fprintf(stderr, "invalid --load address\n");
        return 1;
      }
      continue;
    }
    if (arg == "--pc" && i + 1 < argc) {
      if (!parse_octal_arg(argv[++i], pc)) {
        std::fprintf(stderr, "invalid --pc address\n");
        return 1;
      }
      pc_set = true;
      continue;
    }
    if (arg == "--steps" && i + 1 < argc) {
      try {
        max_steps = std::stoull(argv[++i], nullptr, 0);
      } catch (...) {
        std::fprintf(stderr, "invalid --steps value\n");
        return 1;
      }
      continue;
    }
    std::fprintf(stderr, "unknown option: %s\n", arg.c_str());
    usage(argv[0]);
    return 1;
  }

  if (boot_rf) {
    if (rf_image_path == nullptr) {
      std::fprintf(stderr, "--boot-rf requires --rf-image\n");
      return 1;
    }
    if (binary_path != nullptr || octal_path != nullptr) {
      std::fprintf(stderr, "--boot-rf cannot be combined with --binary/--octal\n");
      return 1;
    }
  } else if ((binary_path == nullptr) == (octal_path == nullptr)) {
    std::fprintf(stderr, "exactly one of --binary or --octal is required\n");
    usage(argv[0]);
    return 1;
  }

  pdp11 cpu;
  cpu.reset();
  if (stop_set) {
    cpu.stop_at(stop_pc);
  }
  for (const std::uint16_t address : watch_bytes) {
    cpu.watch_byte(address);
  }
  for (const std::uint16_t address : watch_words) {
    cpu.watch_word(address);
  }
  cpu.set_trace_io(trace_io);
  cpu.set_history(history);

  std::vector<std::uint8_t> rf_image;
  if (rf_image_path != nullptr) {
    std::ifstream image_file(rf_image_path, std::ios::binary);
    if (!image_file) {
      std::fprintf(stderr, "cannot open RF image: %s\n", rf_image_path);
      return 1;
    }
    rf_image.assign(std::istreambuf_iterator<char>(image_file),
                    std::istreambuf_iterator<char>());
    cpu.unibus.device<Devices::RF11>().set_image(rf_image);
  }

  std::string error;
  bool loaded = false;
  if (boot_rf) {
    constexpr std::uint32_t boot_offset = 01700000U; // byte 491520, track 120
    constexpr std::uint16_t boot_load = 054000;
    if (rf_image.size() < boot_offset + 2048U) {
      std::fprintf(stderr, "RF image too small for boot block\n");
      return 1;
    }
    for (std::uint32_t i = 0; i < 1024U; ++i) {
      const std::uint32_t offset = boot_offset + i * 2U;
      const std::uint16_t word = static_cast<std::uint16_t>(
        rf_image[offset] | (rf_image[offset + 1U] << 8));
      cpu.unibus.write_word(static_cast<std::uint16_t>(boot_load + i * 2U),
                            word);
    }
    cpu.unibus.device<Devices::SwitchRegister>().set_value(0173700);
    cpu.registers[0] = Devices::RF11::base;
    cpu.registers[Types::program_counter] = boot_load;
    loaded = true;
  } else if (binary_path != nullptr) {
    loaded = load_binary(cpu, binary_path, load_address, error);
  } else {
    std::ifstream input(octal_path);
    if (!input) {
      error = std::string("cannot open ") + octal_path;
    } else {
      loaded = load_octal(cpu, input, load_address, error);
    }
    cpu.registers[Types::program_counter] = pc_set ? pc : load_address;
  }

  if (!loaded) {
    std::fprintf(stderr, "load failed: %s\n", error.c_str());
    return 1;
  }

  if (!boot_rf) {
    cpu.registers[Types::program_counter] = pc_set ? pc : load_address;
  }
  cpu.unibus.device<Devices::KL11>().attach(terminal_input, terminal_output);

  std::uint64_t executed = 0;
  while (!cpu.halted && !cpu.faulted && !cpu.stopped &&
         (max_steps == 0 || executed < max_steps)) {
    if (trace) {
      print_trace(cpu);
    }

    // WAIT is an idle state: advance devices and accept wake-up interrupts,
    // but do not consume the instruction budget while the console is idle.
    if (cpu.waiting) {
      // Advance enough idle steps to reach the next clock tick, then yield
      // briefly. This keeps boot/login responsive without consuming the
      // instruction budget.
      constexpr int idle_batch = 1024;
      for (int i = 0; i < idle_batch && cpu.waiting; ++i) {
        (void)cpu.step();
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      continue;
    }

    if (!cpu.step()) {
      if (cpu.waiting) {
        continue;
      }
      break;
    }
    ++executed;
  }

  if (history) {
    cpu.dump_history(stderr, 64);
  }

  if (dump) {
    print_dump(cpu,
               dump_at_set ? dump_address : load_address,
               dump_words);
  }

  if (cpu.stopped) {
    std::fprintf(stderr, "stopped at PC=%06o\n",
                 cpu.registers[Types::program_counter]);
    return 0;
  }

  if (cpu.faulted) {
    std::fprintf(stderr,
                 "CPU fault at PC=%06o after %llu instructions\n",
                 cpu.registers[Types::program_counter],
                 static_cast<unsigned long long>(executed));
    return 2;
  }
  if (cpu.waiting) {
    std::fprintf(stderr,
                 "CPU entered WAIT after %llu instructions\n",
                 static_cast<unsigned long long>(executed));
    return 2;
  }
  if (!cpu.halted) {
    std::fprintf(stderr,
                 "step limit (%llu) reached at PC=%06o\n",
                 static_cast<unsigned long long>(max_steps),
                 cpu.registers[Types::program_counter]);
    return 2;
  }

  return 0;
}
