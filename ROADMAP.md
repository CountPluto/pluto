# Pluto Roadmap

Updated against `main` at `a20992a`.

## Mission

Boot Unix V2 on the PDP-11/20 and grow the emulator into a practical, testable
PDP-11/20 platform.

## Current status

- Unix V2 RF image boots to `login:`. Login `root` / `root` works.
- Shell, filesystem, `ed`, `cp`, `cmp`, `chmod`, `mv`, `rm`, `od`, `cc`, `nm`
  and `size` have been exercised in a pty-driven session.
- `273 passed, 0 failed, 273 total (664 checks)`.
- Implementation style: modern C++, compile-time device tuple, no virtual
  device interface, no runtime registration.

## Completed

### Foundation — Phase 0

- KA11 CPU shell, `pdp11` step/run/reset API.
- 56 KiB RAM Bus with byte/word access and bus-error handling.
- Binary and octal loaders, CLI, instruction trace and final-state dump.
- CPU/ISA test suite and address-mode tests.

### Bus, traps and interrupts — Phases 1a–1c

- `BasicBus<Devices...>` with fixed compile-time device dispatch.
- I/O page `160000–177777`, PSW mapping at `177776`.
- Illegal, reserved, odd-address and bus-error traps.
- PSW priority/T, trap vectors, `RTI`, `WAIT`, `RESET`.
- Stack-overflow redirect.
- Source-specific interrupt acknowledgement.
- Priority-aware interrupt delivery and WAIT wake-up.

### Peripherals

- **KL11 console** at `177560–177567`, vectors `060`/`064`, BR4:
  terminal input/output, reader/punch, latched acknowledgeable IRQs, delayed
  output completion.
- **KW11-L clock** at `177546`, vector `0100`, BR6:
  separate DONE and interrupt-request latches, instruction-count period.
- **RF11/RS11 disk** at `177460–177477`, vector `0204`, BR5:
  register file, DMA, READ/WRITE/WRITE CHECK, DAR/DAE addressing, image boot.
- **KE11-A EAE** at `177300–177317`:
  AC/MQ/SC/SR plus multiply, divide, normalize and shifts.
- **Switch register** at `177570`.

### Unix V2 boot

- `--rf-image` raw image attachment.
- `--boot-rf` M792-style boot block load and RF bootstrap.
- Kernel reaches user space; `login:` and root shell work.
- Root filesystem paths and basic userland utilities verified.
- Critical blocker found and fixed: missing KE11-A caused a vector-4 bus-error
  trap followed by an infinite RF cold-reboot loop.

### Debug and CLI tooling

- `--stop-at`, `--watch`, `--watch-word`.
- `--trace`, `--trace-io`, `--history`.
- `--dump`, `--dump-at`, `--dump-words`.
- Idle `WAIT` no longer consumes the instruction budget; default budget is
  unlimited, with `--steps N` for bounded runs.
- Instruction-level console responsiveness fixes for interactive login.

### Documentation and tests

- 273 unit/integration tests across CPU, Bus, devices, operand modes,
  instructions, traps and debug facilities.
- Tests cover the four production peripherals and the KE11-A.
- Userland test report: `llm/userland-tests/report.md`.

## Milestones

| Milestone | Status |
|---|---|
| M0: CPU/Bus/loader/test foundation | Done |
| M1: kernel starts and runs | Done |
| M2: disk bootstrap and kernel load | Done |
| M3: kernel device initialization | Done |
| M4: shell prompt | Done |
| M5: `login:` prompt | Done |
| M6: run userland command | Done |
| M7: persistent guest filesystem | Pending |
| M8: graphical console/frontend | In progress — Qt console and CPU/device sidebar |

## Pending backlog

### P0 — persistence and current-image fidelity

- **RF image writeback**: guest edits currently exist only in memory and are
  lost when the emulator exits. Add an explicit writeback/save path and a
  safe read-only default.
- Add an integration test or script that boots the actual RF image and checks
  login plus a userland command.
- Clean up the empty pre-existing `src/rf11.cpp`.

### P1 — device and CPU fidelity

- RF11: `NED`/`FRZ`/`ERR` status, disk-address overrun, `WC=0` behavior,
  ADS rotational position, full DAE/CMA handling.
- KL11: verify exact output timing/status-bit behavior against SIMH; test
  latched IRQ acknowledgement under both reader and punch requests.
- KW11-L: decide between instruction-count timing and real 60 Hz simulated
  timing; align interrupt behaviour with SIMH for the 11/20.
- KE11-A: extend conformance tests for divide failure, normalize, and shift
  overflow/carry edge cases.
- CPU audit follow-ups:
  - RTT should trap through vector 4, not reserved vector `010`.
  - Reject register-mode destinations for JMP/JSR.
  - Audit CMP/SUB overflow sign handling.
  - Exact stack red-zone checks on pushes/JSR.
- Decide whether 56 KiB RAM is the intended model versus SIMH's `set cpu 32K`
  reference configuration.

### P2 — tooling and UX

- Graphical KL11 console/frontend — F0/F1 console and basic sidebar are
  implemented; styling, trace and advanced panels remain. See
  [FRONTEND.md](FRONTEND.md).
- Snapshot/restore CPU, RAM and device state.
- Optional disk image validation/mount commands.
- Deterministic clock/interrupt option for reproducible traces.
- Optional differential SIMH instruction-trace comparison.
- CI: build, tests, boot smoke test and userland smoke test.

### P3 — optional platform work

- M792 ROM fidelity versus host-side bootstrap.
- TC11 tape support.
- Performance pass after fidelity work.
- Further instruction and device conformance sweeps.

## Known image/shell limitations

These reproduce under SIMH and are not emulator regressions:

- `pwd`, `ps` and `/usr/bin/tty` are absent / `No command`.
- `wc -l FILE` and `sort FILE` produce no output.
- `cat FILE | sort` leaves input order unchanged.
- `cat FILE > OUT` prints `Output file`; the output file is not created.
- `find` is silent.
- `tty` reports `Not a tty.`

## Test strategy

- Keep the unit suite green at every phase.
- Add device tests with each model change.
- Use the pty harness for login, editing and file-system regression tests.
- Compare ambiguous behavior against SIMH before calling it an emulator bug.
- Add boot and userland smoke tests to CI once persistence and timing settle.
