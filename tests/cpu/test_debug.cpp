/*
 * CPU debug facility tests.
 */
#include "ka11.hpp"
#include "test_framework.hpp"
#include "utilities.hpp"

#include <cstdint>

using namespace test;

namespace {

void
put(pdp11& cpu, std::uint16_t address, std::uint16_t value)
{
  write_word(cpu.unibus, address, value);
}

} // namespace

TEST(cpu_stop_at_pc)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 005000); // CLR R0
  put(cpu, 01002, 000000); // HALT
  cpu.registers[Types::program_counter] = 01000;
  cpu.stop_at(01002);

  const bool first = cpu.step();
  const bool second = cpu.step();

  t.expect_true(first, "first step");
  t.expect_true(!second, "stopped before HALT");
  t.expect_true(cpu.stopped, "stopped flag");
  t.expect_eq(cpu.registers[Types::program_counter], 01002, "stop PC");
}

TEST(cpu_watch_run_stops_at_debug_point)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 005000);
  put(cpu, 01002, 000000);
  cpu.registers[Types::program_counter] = 01000;
  cpu.watch_byte(01000);
  cpu.stop_at(01002);

  const std::uint64_t steps = cpu.run(10);

  t.expect_eq(steps, 1, "executed before stop");
  t.expect_true(cpu.stopped, "stopped");
  t.expect_eq(cpu.registers[Types::program_counter], 01002, "PC");
}
