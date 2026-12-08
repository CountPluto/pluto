/*
 * CPU-level integration tests for the Phase 0 machine.
 *
 * These exercise the production fetch/decode/execute path, not the
 * instruction-level test descriptors used by the rest of the suite.
 */
#include "ka11.hpp"
#include "loader.hpp"
#include "test_framework.hpp"
#include "utilities.hpp"

#include <cstdint>
#include <optional>
#include <sstream>

using namespace test;

namespace {

void
put(pdp11& cpu, std::uint16_t address, std::uint16_t value)
{
  write_word(cpu.unibus, address, value);
}

} // namespace

TEST(cpu_clr_r0_and_halt)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 005000); // CLR R0
  put(cpu, 01002, 000000); // HALT
  cpu.registers[Types::program_counter] = 01000;

  cpu.run(10);

  t.expect_eq(cpu.registers[0], 0, "R0");
  t.expect_eq(cpu.registers[Types::program_counter], 01004, "PC");
  t.expect_true(cpu.halted, "halted");
}

TEST(cpu_mov_add_and_halt)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 012700); // MOV #1,R0
  put(cpu, 01002, 000001);
  put(cpu, 01004, 060000); // ADD R0,R0
  put(cpu, 01006, 000000); // HALT
  cpu.registers[Types::program_counter] = 01000;

  cpu.run(10);

  t.expect_eq(cpu.registers[0], 2, "R0");
  t.expect_eq(cpu.registers[Types::program_counter], 01010, "PC");
  t.expect_true(cpu.halted, "halted");
}

TEST(cpu_branch_taken)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 005000); // CLR R0 -> Z=1
  put(cpu, 01002, 001402); // BEQ +2 -> 01010? target 01010
  put(cpu, 01004, 012701); // MOV #1,R1 (skipped)
  put(cpu, 01006, 000001);
  put(cpu, 01010, 000000); // HALT
  cpu.registers[Types::program_counter] = 01000;

  cpu.run(10);

  t.expect_eq(cpu.registers[1], 0, "R1");
  t.expect_eq(cpu.registers[Types::program_counter], 01012, "PC");
  t.expect_true(cpu.halted, "halted");
}

TEST(cpu_jsr_and_rts)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 004537); // JSR R5,@#01010
  put(cpu, 01002, 01010);
  put(cpu, 01004, 000000); // HALT after return
  put(cpu, 01006, 000000);
  put(cpu, 01010, 000205); // RTS R5
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::stack_pointer] = 02000;
  cpu.registers[5] = 012345;

  cpu.run(20);

  t.expect_eq(cpu.registers[5], 012345, "R5 restored");
  t.expect_eq(cpu.registers[Types::stack_pointer], 02000, "SP restored");
  t.expect_eq(cpu.registers[Types::program_counter], 01006, "PC");
  t.expect_true(cpu.halted, "halted");
}

TEST(cpu_condition_code_dispatch)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 000241); // CLC
  put(cpu, 01002, 000000); // HALT
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::status] = 000017; // N Z V C

  cpu.run(10);

  t.expect_eq(cpu.registers[Types::status], 000016, "PSW");
  t.expect_true(cpu.halted, "halted");
}

TEST(cpu_wait_stops_run)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 000001); // WAIT
  cpu.registers[Types::program_counter] = 01000;

  const std::uint64_t executed = cpu.run(10);

  t.expect_eq(executed, 0, "executed");
  t.expect_true(cpu.waiting, "waiting");
  t.expect_eq(cpu.registers[Types::program_counter], 01002, "PC");
}

TEST(cpu_illegal_instruction_traps_and_rti)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 000004, 03000); // illegal-instruction trap vector
  put(cpu, 000006, 000017); // vector PSW
  put(cpu, 01000, 070000); // EIS group, illegal on the 11/20
  put(cpu, 01002, 000000); // HALT after RTI
  put(cpu, 03000, 000002); // RTI handler
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::stack_pointer] = 02000;
  cpu.registers[Types::status] = 000001; // old C

  cpu.step(); // illegal instruction -> vector 4

  t.expect_true(!cpu.faulted, "not faulted");
  t.expect_eq(cpu.registers[Types::program_counter], 03000, "handler PC");
  t.expect_eq(cpu.registers[Types::stack_pointer], 01774, "trap SP");
  t.expect_eq(cpu.unibus.read_word(01774), 01002, "pushed PC");
  t.expect_eq(cpu.unibus.read_word(01776), 000001, "pushed PSW");
  t.expect_eq(cpu.registers[Types::status], 000017, "vector PSW");

  cpu.step(); // RTI

  t.expect_eq(cpu.registers[Types::program_counter], 01002, "restored PC");
  t.expect_eq(cpu.registers[Types::stack_pointer], 02000, "restored SP");
  t.expect_eq(cpu.registers[Types::status], 000001, "restored PSW");
}

TEST(cpu_bus_error_traps)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 000004, 03000);
  put(cpu, 000006, 000017);
  cpu.registers[Types::program_counter] = 0157777; // odd address
  cpu.registers[Types::stack_pointer] = 02000;
  cpu.registers[Types::status] = 000002;

  cpu.step();

  t.expect_true(!cpu.faulted, "not faulted");
  t.expect_eq(cpu.registers[Types::program_counter], 03000, "handler PC");
  t.expect_eq(cpu.registers[Types::stack_pointer], 01774, "trap SP");
  t.expect_eq(cpu.unibus.read_word(01774), 0157777, "pushed PC");
  t.expect_eq(cpu.unibus.read_word(01776), 000002, "pushed PSW");
  t.expect_eq(cpu.registers[Types::status], 000017, "vector PSW");
}

TEST(cpu_reserved_instruction_traps)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 000010, 03000); // reserved-instruction vector
  put(cpu, 000012, 000017);
  put(cpu, 01000, 000006); // RTT, not part of the 11/20
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::stack_pointer] = 02000;
  cpu.registers[Types::status] = 000004;

  cpu.step();

  t.expect_true(!cpu.faulted, "not faulted");
  t.expect_eq(cpu.registers[Types::program_counter], 03000, "handler PC");
  t.expect_eq(cpu.registers[Types::stack_pointer], 01774, "trap SP");
  t.expect_eq(cpu.unibus.read_word(01774), 01002, "pushed PC");
  t.expect_eq(cpu.unibus.read_word(01776), 000004, "pushed PSW");
  t.expect_eq(cpu.registers[Types::status], 000017, "vector PSW");
}

TEST(cpu_trap_failure_faults)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 070000);
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::stack_pointer] = 0; // trap push hits unmapped I/O

  cpu.step();

  t.expect_true(cpu.faulted, "faulted");
  t.expect_true(cpu.halted, "halted");
}

TEST(cpu_interrupt_is_taken)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 000000); // HALT (not reached)
  put(cpu, 000100, 03000); // interrupt vector
  put(cpu, 000102, 000017); // vector PSW
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::stack_pointer] = 02000;
  cpu.registers[Types::status] = 0;
  cpu.unibus.request_interrupt(Types::Interrupt{000100, 5});

  cpu.step();

  t.expect_true(!cpu.faulted, "not faulted");
  t.expect_eq(cpu.registers[Types::program_counter], 03000, "handler PC");
  t.expect_eq(cpu.registers[Types::stack_pointer], 01774, "trap SP");
  t.expect_eq(cpu.unibus.read_word(01774), 01000, "pushed PC");
  t.expect_eq(cpu.unibus.read_word(01776), 0, "pushed PSW");
  t.expect_eq(cpu.registers[Types::status], 000017, "vector PSW");
  t.expect_true(!cpu.unibus.pending_interrupt().has_value(), "interrupt cleared");
}

TEST(cpu_interrupt_priority_is_masked)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 000000); // HALT
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::stack_pointer] = 02000;
  cpu.registers[Types::status] = 000340; // priority 7
  cpu.unibus.request_interrupt(Types::Interrupt{000100, 6});

  cpu.step();

  t.expect_true(cpu.halted, "halted");
  t.expect_eq(cpu.registers[Types::program_counter], 01002, "PC");
  t.expect_true(cpu.unibus.pending_interrupt().has_value(), "interrupt pending");
}

TEST(cpu_wait_wakes_on_interrupt)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 000001); // WAIT
  put(cpu, 000100, 03000);
  put(cpu, 000102, 000017);
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::stack_pointer] = 02000;
  cpu.registers[Types::status] = 0;

  const std::uint64_t waited = cpu.run(1);
  t.expect_eq(waited, 0, "no interrupt yet");
  t.expect_true(cpu.waiting, "waiting");

  cpu.unibus.request_interrupt(Types::Interrupt{000100, 4});
  const std::uint64_t woken = cpu.run(1);

  t.expect_eq(woken, 1, "woken");
  t.expect_true(!cpu.waiting, "not waiting");
  t.expect_eq(cpu.registers[Types::program_counter], 03000, "handler PC");
  t.expect_eq(cpu.registers[Types::stack_pointer], 01774, "trap SP");
  t.expect_eq(cpu.unibus.read_word(01774), 01002, "pushed PC");
}

TEST(cpu_trace_trap)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 005000); // CLR R0
  put(cpu, 000014, 03000); // trace vector
  put(cpu, 000016, 0); // clear T in handler
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::stack_pointer] = 02000;
  cpu.registers[Types::status] = 000020; // T

  cpu.step();

  t.expect_eq(cpu.registers[Types::program_counter], 03000, "trace handler");
  t.expect_eq(cpu.registers[Types::stack_pointer], 01774, "trap SP");
  t.expect_eq(cpu.unibus.read_word(01774), 01002, "pushed PC");
  t.expect_eq(cpu.unibus.read_word(01776), 000024, "pushed PSW");
  t.expect_eq(cpu.registers[Types::status], 0, "handler PSW");
}

TEST(cpu_reset_instruction_clears_interrupts)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 000005); // RESET
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::status] = 000340; // priority 7
  cpu.unibus.request_interrupt(Types::Interrupt{000100, 5});

  cpu.step();

  t.expect_true(!cpu.unibus.pending_interrupt().has_value(), "interrupt cleared");
  t.expect_eq(cpu.registers[Types::program_counter], 01002, "PC");
}

TEST(cpu_stack_overflow_redirects_trap)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 000003); // BPT
  put(cpu, 000004, 03000); // stack-overflow vector
  put(cpu, 000006, 000017);
  put(cpu, 000014, 02000); // normal BPT vector
  cpu.registers[Types::program_counter] = 01000;
  cpu.registers[Types::stack_pointer] = 0402; // push would cross 0400

  cpu.step();

  t.expect_eq(cpu.registers[Types::program_counter], 03000, "overflow vector");
  t.expect_eq(cpu.registers[Types::stack_pointer], 0376, "trap SP");
  t.expect_eq(cpu.unibus.read_word(0376), 01002, "pushed PC");
  t.expect_eq(cpu.unibus.read_word(0400), 0, "pushed PSW");
}

namespace {
struct ConsoleBackend
{
  static inline std::uint8_t last_output = 0;
  static inline std::optional<std::uint8_t> next_input;
  static std::optional<std::uint8_t> read()
  {
    const std::optional<std::uint8_t> byte = next_input;
    next_input.reset();
    return byte;
  }
  static void write(std::uint8_t byte) { last_output = byte; }
};
} // namespace

TEST(cpu_console_output)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 012737); // MOV #0101,@#177566
  put(cpu, 01002, 000101);
  put(cpu, 01004, 0177566);
  put(cpu, 01006, 000000); // HALT
  cpu.registers[Types::program_counter] = 01000;
  ConsoleBackend::next_input.reset();
  cpu.unibus.device<Devices::KL11>().attach(ConsoleBackend::read,
                                            ConsoleBackend::write);

  cpu.run(10);

  t.expect_eq(ConsoleBackend::last_output, 'A', "console output");
  t.expect_true(cpu.halted, "halted");
}

TEST(cpu_console_input)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 013700); // MOV @#177562,R0
  put(cpu, 01002, 0177562);
  put(cpu, 01004, 000000); // HALT
  cpu.registers[Types::program_counter] = 01000;
  ConsoleBackend::next_input = 'K';
  cpu.unibus.device<Devices::KL11>().attach(ConsoleBackend::read,
                                            ConsoleBackend::write);

  cpu.run(10);

  t.expect_eq(cpu.registers[0], 'K', "console input");
  t.expect_true(cpu.halted, "halted");
}

TEST(cpu_psw_memory_mapping)
{
  pdp11 cpu;
  cpu.reset();
  cpu.registers[Types::status] = 000340;

  cpu.unibus.write_word(0177776, 000240);

  t.expect_eq(cpu.registers[Types::status], 000240, "PSW write");
  t.expect_eq(cpu.unibus.read_word(0177776), 000240, "PSW read");
}

TEST(cpu_step_limit)
{
  pdp11 cpu;
  cpu.reset();
  put(cpu, 01000, 000777); // BR -1: branch to itself
  cpu.registers[Types::program_counter] = 01000;

  const std::uint64_t executed = cpu.run(5);

  t.expect_eq(executed, 5, "executed");
  t.expect_true(!cpu.halted, "not halted");
  t.expect_eq(cpu.registers[Types::program_counter], 01000, "PC");
}

TEST(cpu_octal_loader)
{
  pdp11 cpu;
  cpu.reset();
  std::istringstream input("@01000\n005000\n000000\n");
  std::string error;

  const bool loaded = load_octal(cpu, input, 0, error);

  t.expect_true(loaded, "loaded");
  t.expect_eq(cpu.unibus.read_word(01000), 005000, "CLR word");
  t.expect_eq(cpu.unibus.read_word(01002), 000000, "HALT word");

  cpu.registers[Types::program_counter] = 01000;
  cpu.run(10);

  t.expect_eq(cpu.registers[0], 0, "R0");
  t.expect_true(cpu.halted, "halted");
}
