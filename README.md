# Pluto

Pluto is a PDP-11/20 emulator written in C++.

## Goal

Boot Unix v2.

## Status

- All implemented PDP-11/20 instruction semantics are covered by the test suite.
- Phase 0 is complete: production CPU shell, RAM Bus, loader and CLI.
- Phase 1a is complete: fixed compile-time peripheral dispatch, I/O page and
  bus-error detection. No virtual device interface is used.
- Phase 1b is complete: illegal/bus errors trap through vectors and RTI
  restores state.
- Phase 1c is complete: PSW priority/T, interrupt delivery, `WAIT` wake-up,
  `RESET`, and stack-overflow redirect.
- Phase 2 terminal backend is complete: KL11 console with host terminal I/O and
  reader/punch interrupts. The graphical console remains.
- RF11/RS11 disk foundation is in place: image loading, DMA, interrupts, switch
  register and `--boot-rf` bootstrap.
- KW11-L line clock is implemented, including WAIT wake-up.
- PSW writes at `177776` and CMPB byte compare were added for the RF kernel.
- KE11A EAE added; it fixed the kernel's bus-error reboot loop.
- KL11 console interrupts are latched/acknowledgeable with delayed output; the
  KW11-L DONE and interrupt request are separate.
- **Unix v2 now boots to `login:`**. Logging in as `root` (password `root`) and
  running `ls` works.
- CPU debug facilities (stop-at, watchpoints, I/O tracing, PC history, scoped
  dumps) are available.
- Next: graphical console/front-end work.

## Build

```sh
cmake -S . -B build
cmake --build build
```

## Roadmap

See [ROADMAP.md](ROADMAP.md) for completed work, milestones and the remaining
backlog.

## Run Unix v2

CLI:

```sh
./build/pdp1120 \
  --rf-image .cache/research-unix-v2-beta/s1s2unix_rf.img \
  --boot-rf
```

Qt GUI:

```sh
./build/pdp1120-gui \
  --rf-image .cache/research-unix-v2-beta/s1s2unix_rf.img
```

The GUI starts with a skippable CRT boot animation and advanced CRT effects
(phosphor glow, scanlines, rolling refresh band, vignette, flicker, speckle and
glass reflection). The **CRT FX** toolbar button toggles the effect layer.
The identity bar shows `DEC PDP-11/20` and the dynamic RF11 image basename; no
guest OS is assumed.
Useful automation options:

```text
--no-boot-animation
--no-smooth
--paused
--screenshot FILE
--screenshot-delay MS
--type TEXT
```

GUI full-speed mode:

- The **Smooth ON/OFF** toolbar toggle is enabled by default and gives the CPU
  larger full-speed execution slices.
- Turning it off falls back to smaller slices with idle throttling.
- `--no-smooth` starts the GUI in throttled mode.
- `--paused` starts the machine paused.

The GUI uses three primary states:

- **`● RUNNING`** — emulation is running, including Unix's internal `WAIT` idle
- **`● PAUSED`** — the Pause button/action is active
- **`● HALTED`** — the CPU has halted or faulted

When paused, the toolbar reads **Run** and the console also shows a `PAUSED`
badge.

Console history controls:

- mouse wheel: scroll 3 lines
- PageUp / PageDown: scroll one page
- Ctrl+Home: oldest history
- Ctrl+End: return to live output
- typing returns the view to live output automatically

At `login:` use `root`; the password is `root`.

Octal text image:

```sh
./build/pdp1120 --octal program.oct --trace --dump
```

Raw binary image:

```sh
./build/pdp1120 --binary program.bin --load 01000 --dump
```

Options:

```text
--load ADDR       load address (octal, default 01000)
--pc ADDR         initial PC (octal, default: load address)
--steps N         maximum instructions (0 = unlimited, default)
--smooth          full-speed execution; no idle WAIT throttling
--rf-image FILE   attach an RF11/RS11 disk image
--boot-rf         bootstrap from the RF image
--trace           print each instruction before executing it
--trace-io        log I/O reads/writes with CPU state
--history         print the last 64 PCs on exit
--stop-at ADDR    stop before the instruction at ADDR
--watch ADDR      report byte changes at ADDR
--watch-word ADDR report word changes at ADDR
--dump            dump final registers and memory
--dump-at ADDR    dump from ADDR
--dump-words N    number of words to dump (default 16)
--help            show usage
```

Octal text format:

```text
@01000
005000        ; CLR R0
000000        ; HALT
```

`@addr` sets the load address; words then load sequentially. `#` and `;`
start comments.

## Tests

```sh
cmake -S tests -B tests/build
cmake --build tests/build
./tests/build/pdp11_tests
```

Or:

```sh
ctest --test-dir tests/build --output-on-failure
```

The current suite covers all implemented instruction semantics plus CPU-level
fetch/decode/execute integration tests. See [`tests/README.md`](tests/README.md)
for coverage and [`llm/README.md`](llm/README.md) for findings and fixes.

## References

1. Processor Manual - <https://bitsavers.org/pdf/dec/pdp11/1120/KA11_ProcessorMan_Sep1970.pdf>
2. Processor Handbook - <https://bitsavers.org/pdf/dec/pdp11/handbooks/PDP-1120_Handbook_1972.pdf>
3. Console Manual - <https://bitsavers.org/pdf/dec/pdp11/1120/KY11A_ConsoleManual_Sep1970.pdf>

## AI Disclosure

AI usage is kept very minimal.

Usage:

- Generating and Running Tests
- Analyzing Test Results
- Finding possible bug locations from above
- Logical Analysis
- Phase 0 CPU/Bus/loader/CLI implementation
