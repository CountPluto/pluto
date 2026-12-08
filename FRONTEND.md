# Pluto Frontend Plan

Status: proposal. No GUI code has been added yet.

## Direction

A native retrofuturistic workstation window:

- Large central CRT-style **text console**.
- Narrow right-hand **debug/telemetry column**.
- Bottom collapsible **bus/trace timeline**.
- Everything driven by the same emulator core as the CLI.

The feel should be “1960s mission-control hardware running a 1970s Unix”, not a
generic dark terminal. The console is the hero; the side panels are precise,
readable instrumentation.

## Recommended stack

- **SDL2** for window, input and clipboard.
  - Already installed: SDL2 2.32.74.
- **OpenGL** for fast console texture rendering and optional CRT shader.
  - Already available.
- **Dear ImGui** for the instrumentation/sidebar and debug widgets.
  - Not installed; vendor the MIT-licensed source under `third_party/imgui`.
  - Use the SDL2 + OpenGL3 backends.
- **CMake option** `PLUTO_BUILD_GUI` (default on when SDL2/OpenGL are found).
- Keep the CLI `pdp1120` unchanged; add `pdp1120-gui`.

Alternative if vendoring ImGui is not desired: custom immediate-mode panels on
SDL2/OpenGL. More work, less leverage; not recommended for the first version.

## Screen layout

```text
┌─────────────────────────────────────────────────────────────────────────┐
│ PLUTO // PDP-11/20        ● RUN  ○ WAIT  ○ HALT      00:02:17  1.2 MIPS │
├───────────────────────────────────────────────┬─────────────────────────┤
│                                               │ PROCESSOR               │
│  UNIX V2 CONSOLE                              │ R0 000001  R1 025204    │
│                                               │ R2 177460  R3 000000    │
│  login: root                                  │ R4 000000  R5 000000    │
│  # ls                                         │ SP 100000  PC 001032    │
│  bin   core   dev   etc   tmp   usr           │ PSW 000340  N Z V C     │
│  # _                                          │                         │
│                                               │ DEVICES                 │
│                                               │ KL11 TKS 000300 TPS 000300
│                                               │ KW11 LKS 000140         │
│                                               │ RF11 DCS 000304 head 42 │
│                                               │ KE11 AC 000000 MQ 000000│
│                                               │ SW   173700             │
│                                               │                         │
│                                               │ DISK                    │
│                                               │ track 042 / 127  ● DMA  │
├───────────────────────────────────────────────┴─────────────────────────┤
│ I/O TRACE  /  BREAKPOINTS  /  WATCHPOINTS  /  TIMELINE      [collapse]  │
└─────────────────────────────────────────────────────────────────────────┘
```

At smaller window sizes the right column collapses to a compact register strip.

## Visual language

### Console

- 80×24 character grid (configurable 80×30 / 132×40).
- Monospace bitmap/rounded pixel font bundled for reproducibility.
- Phosphor themes:
  - green (default): `#7CFFB2` on `#07110C`
  - amber: `#FFB86B` on `#120C06`
  - ice: `#9FD8FF` on `#071018`
- Subtle scanlines, soft bloom, vignette, very slight phosphor persistence.
- Bezel with inset screen, status lamps, and a restrained “PLUTO” badge.
- No excessive flicker; motion/effects can be reduced or disabled.

### Instrumentation

- Off-white/olive enamel panels with dark engraved labels and small LEDs.
- Seven-segment or monospaced octal readouts for registers.
- LED states: green run, amber wait, red fault; interrupt LEDs pulse.
- Thin brass/graphite separators, rounded corners, no modern glassmorphism.
- Keep data dense but legible; octal is the primary radix with hex toggle.

## Functional scope

### Console

- Render guest output from the KL11 output callback.
- Keyboard input goes into a byte queue consumed by the KL11 input callback.
- Handle printable ASCII, CR, LF, BS, TAB, BEL and scrolling.
- Optional ANSI/VT100 cursor/clear support for later userland software.
- Scrollback (mouse wheel), copy/paste, configurable font size.
- Local echo is **off**; the guest terminal driver owns echo.

### Machine controls

- Boot, Run/Pause, Step, Reset.
- `--rf-image` and `--boot-rf` equivalent GUI controls; remember last image.
- Speed control: unlimited / throttled / deterministic.
- Status: executed instructions, instructions/second, wait state, halt/fault,
  clock ticks, interrupt counts.

### Debug sidebar

- CPU: registers, PC, SP, PSW bits, priority, T/WAIT state.
- Devices: KL11, KW11-L, RF11, KE11-A, switch register.
- RF11: DCS/WC/CMA/DAR/DAE, track/head activity.
- Interrupt panel: pending sources, current priority, last vector.
- Breakpoints and watchpoints with edit/dump actions.
- Memory hex viewer and optional disassembly around PC.
- I/O trace ring and console/event log with filters.

### Keyboard

- `F5` run/pause, `F10` single-step, `Ctrl-R` reset, `Ctrl-B` boot.
- `F1` help/overlay, `F2` theme, `F3` debug panel toggle.
- `Ctrl-Shift-C/V` copy/paste console.

## Architecture

```text
src/                      existing CPU/Bus/devices
frontend/
  main.cpp                window + main loop
  app.hpp/.cpp            orchestration, frame budget
  session.hpp/.cpp        machine lifecycle, boot, run state
  terminal_screen.hpp     grid, control chars, scrollback
  console_backend.hpp     KL11 input/output adapter
  debug_snapshot.hpp      immutable per-frame state
  ui/theme.hpp            colors, fonts, metrics
  ui/console_view.cpp
  ui/sidebar.cpp
  ui/trace_panel.cpp
  ui/crt_overlay.cpp
  input/keymap.cpp
```

### Core changes

1. Extract the machine boot/session logic currently in `src/main.cpp` into a
   reusable `MachineSession` so CLI and GUI share it.
2. Add a static core library target (`pdp11_core`) used by CLI, GUI and tests.
   `src/main.cpp` remains the CLI entry point.
3. Extend KL11 attachment with a context pointer:
   `attach(input, output, void* context)` while keeping the existing overload.
   The GUI uses a console backend; the CLI keeps stdio.
4. Add an immutable debug snapshot API:
   registers, running state, step count, device-readable state, interrupt
   summary, recent I/O events. Avoid exposing mutable device internals to UI.
5. Keep the terminal emulator and console adapter outside the CPU.

### Threading

**MVP:** run the CPU on the UI thread in short time-budgeted batches.

- Each frame: pump SDL/ImGui events, execute CPU for ~4–8 ms, render.
- No locks, no races; debug snapshots are immediate.
- Input latency is at most one frame.
- This is enough for Unix V2 on current hardware.

If profiling later shows input/render stutter:

- move CPU to a worker thread;
- machine owns its own state;
- UI receives double-buffered snapshots;
- commands and console input go through a small lock-free/Mutex queue.

Do not start with a threaded design; it adds risk without proving a need.

## Staged implementation

### F0 — frontend foundation

- Write this plan.
- Confirm dependency approval: vendor ImGui; use system SDL2/OpenGL.
- Refactor CMake into `pdp11_core`, `pdp1120`, `pdp1120-gui`.
- Extract shared boot/session code from the CLI.
- No visual output yet.

### F1 — console MVP

- SDL2 window with retro bezel.
- `TerminalScreen` model with tests for CR/LF/BS/TAB/wrap/scrolling.
- KL11 console adapter: guest output to screen, SDL text input to guest.
- Boot the RF image and log in from inside the window.
- Run/Pause/Step/Reset controls.

### F2 — debug sidebar

- Registers, PSW, PC/SP, run state, instruction/clock counters.
- Device readouts and interrupt LEDs.
- RF11 track/head/activity panel.
- Frame-budget loop and performance readout.

### F3 — retro finish

- Bundled font, green/amber/ice themes.
- Scanlines, bloom, vignette, subtle CRT curvature option.
- Bezel hardware details, LEDs, labels, responsive layout.
- Reduced-motion and high-contrast options.

### F4 — advanced instrumentation

- Breakpoints and watchpoints.
- Memory hex viewer and disassembly around PC.
- I/O trace ring and timeline.
- Screenshots, session save/load, maybe snapshot restore.

### F5 — hardening

- Headless screenshot/UI smoke test (`SDL_VIDEODRIVER=dummy`).
- Automated boot-to-login smoke test.
- CI build with GUI enabled and disabled.
- Documentation and packaging notes.

## Testing strategy

- **Unit:** terminal grid behavior, input key mapping, octal formatting,
  debug snapshot conversion.
- **Session:** boot image headlessly, run until `login:`, inject `root`, verify
  `# ` prompt; reuse the pty/userland harness.
- **UI smoke:** create window with dummy SDL video driver, render a few frames,
  verify no crash.
- **Golden screenshots:** optional; only after styling stabilizes.
- Existing 273-test suite must stay green.

## Risks and mitigations

| Risk | Mitigation |
|---|---|
| GUI scope creep | F0/F1 console only; debug panels staged |
| Dependency availability | SDL2/OpenGL present; vendor ImGui source, pin commit |
| UI thread stutter | time-budgeted batches; worker thread only if needed |
| Keyboard/terminal mismatch | test Enter/BS/echo against real image; guest owns echo |
| Retro effects hurt readability | defaults subtle; all effects toggleable |
| Complex debug coupling | immutable snapshots, no direct device internals |

## Open decisions

1. Approve **SDL2 + OpenGL + vendored Dear ImGui**.
2. Bundle a font (suggest IBM Plex Mono or a public-domain terminal font).
3. Default theme: green phosphor vs amber.
4. Console size: 80×24 vs 80×30.
5. Whether the first release includes memory/disassembly panels or only CPU and
   device telemetry.

## Immediate next step

After dependency approval:

1. add `third_party/imgui`;
2. refactor CMake into a core library;
3. implement `TerminalScreen` with tests;
4. create the first SDL2 window and boot to `login:` inside it.
