# Pluto Frontend Plan

Status: F0/F1 implemented. A Qt 6 console window, worker-thread CPU runner,
login boot, console input, and a basic CPU/device sidebar are in place.
Screenshots from the headless smoke test: `llm/frontend-login.png` and
`llm/frontend-shell.png`. Retro styling, trace and advanced instrumentation
remain.

## Direction

A native retrofuturistic workstation window:

- Large central CRT-style **text console**.
- Narrow right-hand **debug/telemetry column**.
- Bottom collapsible **bus/trace timeline**.
- Everything driven by the same emulator core as the CLI.

The feel should be “1960s mission-control hardware running a 1970s Unix”, not a
generic dark terminal. The console is the hero; the side panels are precise,
readable instrumentation.

## Stack decision

### Recommended: Qt 6 Widgets

- Qt 6.12.1 `Widgets`, `Gui`, `Core` and `OpenGLWidgets` are already installed.
- `QMainWindow`, `QDockWidget`, `QTabWidget` and layouts map directly onto the
  console-plus-instrumentation layout.
- A custom `ConsoleWidget` uses `QPainter` for the text grid, scrollback,
  selection, CRT overlays and bezel. `QOpenGLWidget` is optional for a shader.
- Qt handles high-DPI scaling, clipboard, keyboard focus, menus, settings and
  accessibility better than a custom immediate-mode UI.
- `QtTest` plus `QT_QPA_PLATFORM=offscreen` gives us testable UI and screenshots.
- No new dependency installation is required.
- License: Qt Widgets/OpenGLWidgets are LGPLv3; the project is AGPLv3. Dynamic
  linking and the normal relink/notice obligations are compatible.

### Alternative: SDL2 + Dear ImGui

- SDL2 2.32.74 and OpenGL are installed.
- Dear ImGui is not installed; it would need to be vendored under
  `third_party/imgui`.
- ImGui is faster to write for dense debug panels and gives complete control
  over CRT shaders.
- More custom work for menus, settings, clipboard, IME, accessibility and
  native widgets. UI tests are also harder.

### Practical recommendation

Use **Qt 6 Widgets** for the application shell and debug panels, with a custom
`QPainter` console widget. Keep the terminal-screen model independent of Qt so
it remains unit-testable. Add `QOpenGLWidget`/shader effects only if the
`QPainter` CRT treatment is not sufficient.

| Criterion | Qt 6 Widgets | SDL2 + ImGui |
|---|---|---|
| Already installed | Yes | SDL2 yes; ImGui no |
| Native widgets/menus/accessibility | Strong | Weak |
| High-DPI/IME/clipboard | Built in | Manual |
| Debug panel development speed | Medium | Fast |
| Retro custom painting | Strong via QPainter | Strong via ImGui draw lists |
| CRT shader | QOpenGLWidget | Native OpenGL |
| UI testing | QtTest/offscreen | Difficult |
| Dependency/runtime weight | Heavier Qt runtime | Lighter |
| Licensing | LGPLv3/Qt modules | MIT ImGui + zlib SDL2 |

- **CMake option** `PLUTO_BUILD_GUI` (default on when Qt 6 is found).
- Keep the CLI `pdp1120` unchanged; add `pdp1120-gui`.

### Implemented in F0/F1

- `pdp11_core` static core library shared by CLI and GUI.
- Shared `Machine::read_rf_image` / `Machine::apply_rf_boot` session helpers.
- Qt 6 `QMainWindow` with toolbar controls.
- Custom `QPainter` console with scanlines and a fitted 80x24 monospace grid.
- Worker-thread CPU execution with mutex-protected debug snapshots and a
  console output queue.
- KL11 context-aware input/output callbacks.
- Login and shell input verified headlessly.
- Skippable CRT startup animation: power-on beam, PLUTO title, device
  diagnostics, progress bar and fade into the guest console.
- Full-speed mode in both frontends: CLI `--smooth` and the GUI
  **Full Speed ON/OFF** toolbar toggle (default on). ON uses larger
  unthrottled CPU slices; OFF uses smaller slices with idle sleeps. The status
  line reports `FULL SPEED` or `THROTTLED`.
- Pause indication: toolbar changes to **Run**, identity lamp shows `● PAUSED`,
  and the console displays a prominent `PAUSED` badge.
- Primary emulation states are only **RUNNING**, **PAUSED**, and **HALTED**.
  Unix's internal idle `WAIT` is not surfaced as a separate state.
- Console scrollback with a styled vertical scrollbar, mouse-wheel and
  PageUp/PageDown navigation, Ctrl+Home/Ctrl+End, history offset indicator,
  and automatic return to live output when typing.
- Dynamic identity bar above the console: PLUTO, `DEC PDP-11/20`, RF11 image
  basename (full path in tooltip) and a ready lamp. No guest OS label is
  hardcoded; the image is treated as a ROM/disk payload.
- Advanced CRT post-processing with a toolbar toggle:
  phosphor glow and chromatic fringe, scanlines, rolling refresh band,
  vignette/curved-glass falloff, slow flicker, sparse phosphor speckle and a
  faint glass reflection.
- Headless screenshot/console-text smoke options:
  `--screenshot FILE`, `--screenshot-delay MS`, `--type TEXT` and
  `--no-boot-animation`.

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
  main_window.hpp/.cpp    QMainWindow, menus, docks, status bar
  session.hpp/.cpp        machine lifecycle, boot, run state
  terminal_screen.hpp     grid, control chars, scrollback
  console_widget.hpp/.cpp QPainter console, selection, CRT overlay
  console_backend.hpp     KL11 input/output adapter
  debug_snapshot.hpp      immutable per-frame state
  ui/theme.hpp            colors, fonts, metrics
  ui/cpu_panel.cpp        registers/PSW/interrupts
  ui/device_panel.cpp     KL11/KW11/RF11/KE11/SWITCH
  ui/trace_panel.cpp      I/O trace and events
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

**MVP:** run the CPU on the Qt GUI thread in short time-budgeted batches.

- Each tick: let Qt process events, execute CPU for ~4–8 ms, update the console
  and repaint.
- Drive it from a `QTimer` at 0–1 ms rather than a manual event loop.
- No locks, no races; debug snapshots are immediate.
- Input latency is at most one frame.
- This is enough for Unix V2 on current hardware.

If profiling later shows input/render stutter:

- move CPU to a worker thread;
- machine owns its own state;
- UI receives double-buffered snapshots;
- commands and console input go through Qt queued signals or a small
  Mutex-protected queue.

Do not start with a threaded design; it adds risk without proving a need.

## Staged implementation

### F0 — frontend foundation

- Write this plan.
- Confirm the Qt 6 dependency choice.
- Refactor CMake into `pdp11_core`, `pdp1120`, `pdp1120-gui`.
- Extract shared boot/session code from the CLI.
- No visual output yet.

### F1 — console MVP

- Qt `QMainWindow` with a retro bezel and console.
- `TerminalScreen` model with tests for CR/LF/BS/TAB/wrap/scrolling.
- KL11 console adapter: guest output to screen, Qt key events to guest.
- Boot the RF image and log in from inside the window.
- Run/Pause/Step/Reset controls in a toolbar and menu.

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

- Headless screenshot/UI smoke test (`QT_QPA_PLATFORM=offscreen`).
- Automated boot-to-login smoke test.
- CI build with GUI enabled and disabled.
- Documentation and packaging notes.

## Testing strategy

- **Unit:** terminal grid behavior, input key mapping, octal formatting,
  debug snapshot conversion.
- **Session:** boot image headlessly, run until `login:`, inject `root`, verify
  `# ` prompt; reuse the pty/userland harness.
- **UI smoke:** create window with the Qt offscreen platform, render a few
  frames, verify no crash and capture a QImage.
- **Golden screenshots:** optional; only after styling stabilizes.
- Existing 273-test suite must stay green.

## Risks and mitigations

| Risk | Mitigation |
|---|---|
| GUI scope creep | F0/F1 console only; debug panels staged |
| Dependency availability | Qt 6 Widgets/OpenGLWidgets already installed |
| Qt runtime weight | Keep GUI as a separate optional target |
| Qt LGPL obligations | dynamic linking; ship notices/relink rights |
| UI thread stutter | time-budgeted batches; worker thread only if needed |
| Keyboard/terminal mismatch | test Enter/BS/echo against real image; guest owns echo |
| Retro effects hurt readability | defaults subtle; all effects toggleable |
| Complex debug coupling | immutable snapshots, no direct device internals |

## Open decisions

1. Confirm **Qt 6 Widgets + QPainter console** instead of SDL2 + ImGui.
2. Bundle a font (suggest IBM Plex Mono or a public-domain terminal font).
3. Default theme: green phosphor vs amber.
4. Console size: 80×24 vs 80×30.
5. Whether the first release includes memory/disassembly panels or only CPU and
   device telemetry.

## Immediate next step

After Qt approval:

1. refactor CMake into a core library and add a Qt 6 GUI target;
2. implement `TerminalScreen` with tests;
3. create the first `QMainWindow` and boot to `login:` inside its console;
4. add the CPU/device sidebar.
