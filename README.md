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
  reader/punch interrupts.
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
- The Qt graphical console includes a CRT startup animation, CRT effects,
  scrollback, machine/image identity, pause state and explicit full-speed/throttled modes.
- Next: richer debug instrumentation and packaging.

## Dependencies

### Required

- Linux (the CLI terminal backend uses POSIX `poll`, `read` and `unistd`)
- A C++26-capable compiler, tested with GCC 16
- CMake 3.20 or newer
- POSIX threads support

### Optional

- **Qt 6 Widgets** for the graphical frontend, tested with Qt 6.12.1
  (`qt6-base-dev` on Debian/Ubuntu, `qt6-qtbase-devel` on Fedora, `qt6-base`
  on Arch). The CLI builds and runs without Qt.
- A monospace font, preferably Noto Sans Mono or DejaVu Sans Mono, for the GUI
  console.
- Python 3 with `pty` support for the optional pty-driven userland test harness.

The Unix v2 RF11 image is runtime data, not a build dependency.

### Package examples

Debian/Ubuntu:

```sh
sudo apt install build-essential cmake qt6-base-dev
```

Fedora:

```sh
sudo dnf install gcc-c++ cmake qt6-qtbase-devel
```

Arch:

```sh
sudo pacman -S base-devel cmake qt6-base
```

## Build

```sh
cmake -S . -B build
cmake --build build --parallel
```

The default configuration is `Release`. To choose a configuration explicitly:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

For a debug build:

```sh
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug --parallel
```

For an older x86-64 CPU, force the baseline ISA instead of allowing
host-specific vectorization:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS_RELEASE="-O2 -DNDEBUG -march=x86-64 -mtune=generic"
cmake --build build --parallel
```

Qt 6 Widgets must be installed for the GUI target. On Arch:

```sh
sudo pacman -S --needed base-devel cmake qt6-base
```

The Qt GUI target is built by default when Qt 6 Widgets is found. To build only
the CLI:

```sh
cmake -S . -B build -DPLUTO_BUILD_GUI=OFF
cmake --build build --parallel
```

Build outputs:

- `build/pdp1120` — command-line emulator
- `build/pdp1120-gui` — Qt graphical console, when Qt 6 is available

Quick checks:

```sh
./build/pdp1120 --help
./build/pdp1120-gui --help
```

## Roadmap

See [ROADMAP.md](ROADMAP.md) for completed work, milestones and the remaining
backlog.

## Getting the disk image

The Unix v2 boot image is not checked into this repository. The required file is
`s1s2unix_rf.img`.

It comes from the Research UNIX V2 Beta image set. Clone it into the project
directory and use the image path from that directory:

```sh
git clone https://github.com/TheBrokenPipe/Research-UNIX-V2-Beta \
  research-unix-v2-beta
```

Set the image path for the examples below:

```sh
export RF_IMAGE=research-unix-v2-beta/s1s2unix_rf.img
```

## Run Unix v2

CLI:

```sh
./build/pdp1120 \
  --rf-image "$RF_IMAGE" \
  --boot-rf
```

Qt GUI:

```sh
./build/pdp1120-gui \
  --rf-image "$RF_IMAGE"
```

At `login:` use `root`; the password is `root`.

The GUI needs a working `DISPLAY` or Wayland session. If Qt was not found at
configure time, `pdp1120-gui` will not exist; use the CLI or install Qt 6
Widgets and reconfigure.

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

- The **Full Speed ON/OFF** toolbar toggle is enabled by default and gives the
  CPU larger full-speed execution slices.
- Turning it off switches to **THROTTLED** mode: smaller CPU slices with idle
  sleeps.
- The status panel always shows the active mode as `FULL SPEED` or
  `THROTTLED`.
- `--no-smooth` starts the GUI in throttled mode (kept as a compatibility
  option).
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
