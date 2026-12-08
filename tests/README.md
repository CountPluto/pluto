# PDP-11/20 instruction tests

This suite covers every instruction implemented in `src/instructions/` except
the console-dependent `WAIT`, `HALT` and `RESET`, which are intentionally
unimplemented.

Coverage includes:

- all single-operand instructions;
- double-operand MOV/MOVB, ADD, SUB, CMP/CMPB, BIS/BISB, BIT/BITB, BIC/BICB;
- all conditional and unconditional branches;
- JMP, JSR, RTS, RTI;
- EMT, TRAP, BPT and IOT traps;
- all condition-code operators.

## Build and run

From the project root:

```sh
cmake -S tests -B tests/build
cmake --build tests/build
./tests/build/pdp11_tests
```

One-liner:

```sh
cmake -S tests -B tests/build && cmake --build tests/build && ./tests/build/pdp11_tests
```

CTest is also registered:

```sh
ctest --test-dir tests/build --output-on-failure
```

The executable prints every test name and any failing assertion with actual and
expected values.

## Current result

```text
277 passed, 0 failed, 277 total (674 checks)
```

All covered instructions, CPU integration tests, Bus and device tests pass. The
findings and fixes from the test-driven work are consolidated in
[`llm/README.md`](../llm/README.md).

## Framework design

The framework in `support/test_framework.hpp` is template-based:

- Instruction descriptors (`op::Mov`, `op::Add`, `branch::Beq`, ...) bind an
  implementation function to its opcode/base. `Machine::execute<T>` resolves
  dispatch at compile time; there is no runtime opcode switch.
- `Machine` provides `execute` (single operand), `execute_double`,
  `execute_branch`, `execute_word` (fixed-word instructions), `execute_jmp`,
  `execute_jsr` and `execute_rts`.
- Tests are registered in a fixed `std::array<TestCase, 512>`; no heap
  allocation and no `std::vector` growth.
- One `Context`/`Machine` is reused for every test; each test resets it.
- Register and branch cases are `constexpr std::array` tables expanded at
  compile time with `std::index_sequence` and fold expressions. Every case is
  still registered as an individually named test.
- Assertions use `std::source_location`, `std::string_view` and `std::span`;
  condition codes use a small `Flags` type with `operator|`.
- `tests/cpu/` exercises the production `pdp11::step()`/`run()` path rather
  than the instruction descriptors.
- Instruction-level tests do not execute `WAIT`/`HALT`/`RESET`; CPU integration
  tests cover `HALT` and `WAIT`, and the illegal-instruction fault path.

## Layout

```text
tests/
├── CMakeLists.txt
├── main.cpp
├── support/
│   └── test_framework.hpp
├── decode/
│   └── test_extract.cpp
├── addressing/
│   └── test_addressing.cpp
├── operand/
│   └── test_operand.cpp
├── cpu/
│   └── test_cpu.cpp
├── bus/
│   └── test_bus.cpp
├── devices/
│   └── test_kl11.cpp
└── instructions/
    ├── single_operand/
    │   ├── general/              CLR, COM, INC, DEC, NEG, TST
    │   ├── multiple_precision/   ADC, SBC
    │   ├── shift_rotate/         ASL, ASR, ROL, ROR
    │   └── byte_swap/            SWAB
    ├── double_operand/           MOV, ADD, SUB, CMP/CMPB, BIS/BIT/BIC
    ├── branches/                 BR, BEQ, BNE, BMI, BPL, BCS, BCC,
    │                             BVS, BVC, BLT, BGE, BLE, BGT, BHI, BLOS
    └── control/
        ├── test_jmp.cpp          JMP
        ├── test_jsr_rts.cpp      JSR, RTS
        ├── test_traps.cpp        EMT, TRAP, BPT, IOT, RTI
        └── test_condition_codes.cpp  CLC/SEC ... CCC/SCC
```

`tests/CMakeLists.txt` compiles the instruction sources plus `ka11.cpp` and
`loader.cpp`; `types.hpp` is header-only. It excludes `src/main.cpp`, `wait.cpp`, `halt.cpp`
and `reset.cpp`.

## Coverage

### Single operand

| Instruction | Handbook | Tests | Passing |
| --- | ---: | ---: | ---: |
| CLR/CLRB, COM/COMB, INC/INCB, DEC/DECB, NEG/NEGB, TST/TSTB | 42-47 | 49 | 49 |
| ADC/ADCB, SBC/SBCB | 52-53 | 18 | 18 |
| ASL/ASLB, ASR/ASRB, ROL/ROLB, ROR/RORB | 49-56 | 25 | 25 |
| SWAB | 57 | 6 | 6 |
| Addressing-mode side effects | 22-35 | 10 | 10 |
| Operand resolution | 3.3, 3.4 | 6 | 6 |
| Decode | 3.1, 3.2 | 8 | 8 |

### Double operand

| Instruction | Handbook | Tests | Passing | Notes |
| --- | ---: | ---: | ---: | --- |
| MOV/MOVB | 59-60 | 8 | 8 | register, immediate, byte sign-extension, memory-to-memory, both autoincrement |
| ADD | 61 | 6 | 6 | carry-out cases pass |
| SUB | 62 | 6 | 6 | borrow cases pass |
| CMP/CMPB | 63 | 8 | 8 | word and byte borrow/overflow cases pass |
| BIS/BISB, BIT/BITB, BIC/BICB | 65-67 | 8 | 8 | C unaffected, V cleared, byte forms |

### Branches

| Group | Handbook | Tests | Passing |
| --- | ---: | ---: | ---: |
| BR | 69 | 2 | 2 |
| BEQ, BNE, BMI, BPL, BCS, BCC, BVS, BVC | 71-78 | 17 | 17 |
| BLT, BGE, BLE | 80-82 | 9 | 9 |
| BGT | 83 | 5 | 5 |
| BHI, BLOS | 85-86 | 6 | 6 |

Every branch test checks both PC and that the condition codes are unchanged.

### Control, traps and condition codes

| Group | Handbook | Tests | Passing |
| --- | ---: | ---: | ---: |
| JMP | 106 | 6 | 6 |
| JSR | 91-92 | 3 | 3 |
| RTS | 90 | 2 | 2 |
| EMT, TRAP, BPT, IOT | 93-97 | 4 | 4 |
| RTI | 105 | 1 | 1 |
| CLC/SEC, CLV/SEV, CLZ/SEZ, CLN/SEN | 107-108 | 8 | 8 |
| CLVC, CCC, SCC | 107-108 | 3 | 3 |

### CPU integration (Phase 0–1c)

| Test | Covers |
| --- | --- |
| `cpu_clr_r0_and_halt` | decode, CLR, HALT |
| `cpu_mov_add_and_halt` | immediate/double dispatch |
| `cpu_branch_taken` | branch dispatch and PC |
| `cpu_jsr_and_rts` | JSR/RTS through the CPU |
| `cpu_condition_code_dispatch` | condition-code decode |
| `cpu_wait_stops_run` | WAIT state |
| `cpu_illegal_instruction_traps_and_rti` | illegal-instruction trap, stack frame, RTI |
| `cpu_bus_error_traps` | bus/odd-address trap |
| `cpu_reserved_instruction_traps` | reserved-instruction vector 010 |
| `cpu_trap_failure_faults` | trap stack/vector failure |
| `cpu_interrupt_is_taken` | interrupt vector and stack frame |
| `cpu_interrupt_priority_is_masked` | PSW priority masking |
| `cpu_wait_wakes_on_interrupt` | WAIT wake-up |
| `cpu_trace_trap` | T-bit trace trap |
| `cpu_reset_instruction_clears_interrupts` | RESET device state |
| `cpu_stack_overflow_redirects_trap` | stack-overflow vector |
| `cpu_step_limit` | run() step limit |
| `cpu_console_input` | CPU read from KL11 TKB |
| `cpu_console_output` | CPU write to KL11 TPB |
| `cpu_psw_memory_mapping` | PSW at 177776 |
| `cpu_stop_at_pc` | stop-before-PC debug point |
| `cpu_watch_run_stops_at_debug_point` | watchpoint + stop interaction |
| `cpu_octal_loader` | octal loader integration |

### Bus (Phase 1a)

| Test | Covers |
| --- | --- |
| `bus_dispatches_word_access_to_device` | compile-time device tuple, word access |
| `bus_dispatches_byte_access_to_device` | byte access |
| `bus_reset_resets_devices` | device reset |
| `bus_unmapped_io_sets_error` | unmapped I/O bus error |
| `bus_odd_word_access_sets_error` | odd-address error |
| `bus_last_ram_word_is_readable` | RAM boundary |
| `bus_interrupt_keeps_highest_priority` | interrupt priority queue |
| `bus_reset_devices_preserves_ram_and_clears_interrupts` | device reset semantics |

### Devices (Phase 2–4)

| Test | Covers |
| --- | --- |
| `kl11_reset_status` | TKS/TPS reset values |
| `kl11_output_writes_character` | TPB output and READY |
| `kl11_input_sets_done_and_read_clears_it` | input DONE/TKB behavior |
| `kl11_reader_interrupt` | reader vector 060 and BR4 |
| `kl11_punch_interrupt` | punch vector 064 and BR4 |
| `rf11_reset_status_and_registers` | RF11 register map and RDY |
| `rf11_read_transfers_disk_to_memory` | RF11 READ/DMA |
| `rf11_write_transfers_memory_to_disk` | RF11 WRITE/DMA |
| `rf11_interrupt_and_dcs_read_acknowledges` | RF11 vector 204/BR5 |
| `rf11_boot_block_address` | RF11 track 120 boot mapping |
| `switch_register_reads_value` | console switch register 177570 |
| `ke11a_accumulator_and_mq` | EAE AC/MQ registers |
| `ke11a_multiply` | EAE multiply |
| `ke11a_divide` | EAE divide |
| `rf11_acknowledge_clears_only_rf11_source` | source-specific RF11 interrupt ack |
| `kw11l_monitor_sets_and_clears` | line-clock monitor bit |
| `kw11l_interrupt` | line-clock vector 100/BR6 |
| `interrupt_ack_clears_only_selected_source` | source-specific interrupt acknowledgement |

## Condition-code reference

For byte operations "negative" is bit 7 and "zero" is the low byte being zero.

| Instruction | N | Z | V | C |
| --- | --- | --- | --- | --- |
| CLR | 0 | 1 | 0 | 0 |
| COM | result < 0 | result = 0 | 0 | 1 |
| INC / DEC | result < 0 | result = 0 | old boundary | unaffected |
| NEG | result < 0 | result = 0 | result = 100000 | result != 0 |
| TST | operand < 0 | operand = 0 | 0 | 0 |
| ADC | result < 0 | result = 0 | old = 077777 and C=1 | old = 177777 and C=1 |
| SBC | result < 0 | result = 0 | result = 100000 | 0 iff result=0 and C=1 |
| ASL/ASR/ROL/ROR | result < 0 | result = 0 | N xor C | shifted-out bit |
| MOV | src < 0 | src = 0 | 0 | unaffected |
| ADD | result < 0 | result = 0 | signed overflow | carry out |
| SUB | result < 0 | result = 0 | signed overflow | borrow (dst < src) |
| CMP | (src-dst) < 0 | src = dst | signed overflow | borrow (src < dst) |
| BIT | AND < 0 | AND = 0 | 0 | unaffected |
| BIC/BIS | result < 0 | result = 0 | 0 | unaffected |

Branch conditions follow the handbook pages 69-88.

## Test findings

All 277 tests pass. The main issues found and fixed while building this suite
were:

- register writes falling through into memory location 0;
- NEG/NEGB carry inversion;
- ADC/SBC C=0 retention and ADC V/C boundaries;
- SWAB Z defined on the low byte;
- BGT condition;
- trap vectors written as decimal instead of octal;
- ADD/SUB/CMP carry and borrow derived from signed arithmetic;
- JMP effective address and its autoincrement special case;
- JSR destination/linkage handling;
- RTI stack-pop direction.

The consolidated write-up, including handbook page references, is in
[`llm/README.md`](../llm/README.md).

## ISA boundary and exclusions

- `WAIT`, `HALT`, `RESET`: 11/20 instructions, but unimplemented because they
  need the console layer.
- `ADDB`, `SUBB`: do not exist on the PDP-11/20; ADD and SUB are word-only.
- `RTT`, `MARK`, `MFPI`, `MTPI`, `SPL`: PDP-11/45 instructions, not PDP-11/20.


## Frontend

Terminal-screen model tests cover printing, CRLF, wrapping, scrolling, backspace, tabs and bell.
