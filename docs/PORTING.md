# Porting iUI from C# to C++ — status and plan

> **The module-by-module plan, dependency order and per-type checklist are in `PORTING_CHECKLIST.md`** (generated from `tools/port_manifest.py`). This page keeps the translation notes and the verification status of the Windows host.

The C++ port keeps the architecture of the restructured C# solution: a **platform- and domain-neutral core**, **domain stacks**,
and **platform connectors**. The dependency rules are enforced twice: `make` compiles each layer against an include tree that
contains only the headers it may use, and `tools/check_layers.py` scans for forbidden includes and platform tokens.

| C# project | C++ module(s) (see checklist for the full list) | Status |
|---|---|---|
| `iUI.Core` geometry, visual tree, layout, hit-test | `core/base`, `core/visual` | ported + tested |
| input routing (capture, focus, hover, click counting, tunnel/bubble) | `core/input/types`, `core/input/routing` | ported + tested |
| `DisplayList` / `DrawingContext` / `PathData` | `core/rendering/display_list`, `core/rendering/drawing` | ported + tested |
| neutral `Window`, placement math + store, dispatcher, `Application` | `core/window`, `core/app` | ported + tested |
| connector contract (`iUI.Platform`) | `core/platform` | ported (interfaces + headless defaults) |
| clipboard, text measurement, `TextInputAssembler` | `core/services`, `core/text`, `core/input/routing` | ported + tested |
| `iUI.Domains.Media` | `media/*` | ported + tested (widgets derive from `Control`; no adapter layer needed) |
| `iUI.Platform.Windows`: key/mouse/pen translation, window styles | `platform/win32` (pure part) | ported + tested on any OS |
| `iUI.Platform.Windows`: HWND host, message loop, D2D renderer glue, DirectWrite metrics, clipboard/dialogs/cursors/fonts/screens | `platform/win32/host` | **written, type-checked against a stub SDK only** (see below) |
| `iUI.Platform.Windows`: Windows spell checker (ISpellChecker COM), IME candidate window, custom `.cur` cursors | Windows-only target | not yet |
| controls (Button, TextBox, ListBox, ComboBox, Slider, ...), styling/theming, animation, binding, commands, docking, accessibility, icons, popups/overlays | `core/controls/*`, `core/styling/*`, `core/animation/*`, `core/binding`, `core/commands/*`, `core/docking/*`, `core/accessibility/*`, `core/rendering/icons` | **not yet** (Phase 3) |
| `iUI.Domains.Publishing` | `publishing/*` | **not yet** (Phase 4) |

## What changed in the translation

* Events: `Event<Args&>` (multicast, safe to modify during raise) instead of C# events; handlers receive `Args&` so `handled` works the same.
* Ownership: containers own children through `unique_ptr`; destroying or removing a visual clears it from capture, focus and hover automatically.
* Text is UTF-8 `std::string`; `TextInputAssembler` joins UTF-16 surrogate pairs from the platform into UTF-8.
* Animation: a visual that returns `wants_tick()` is ticked by `Window::tick_all(dt)`, which the host calls once per frame
  (replaces per-control timers; the real-time audio thread still talks to the UI only through `LevelBridge` / `SpscRing`).
* The media widgets draw straight into `DrawingContext` (arcs through `PathData`), so the C# `IDrawingContext` adapter disappears.
* `ILayout` caching rules are unchanged: `measure` is skipped when valid and the available size is the same; `Window::update_layout` runs up to three passes.

## The Windows host (written; needs its first real Windows build)

`include/iui/platform/win32/host` and `src/platform/win32/host` hold the Windows-only half of the connector:

* `Win32WindowHost`: HWND, window class and procedure, message loop and modal loop, per-monitor DPI, mouse / keyboard / IME / pen
  (WM_POINTER) / file-drop translation into `Window::process_*`, capture, cursors, activation, move/size notifications,
  a 16 ms frame timer that calls `Window::tick_all` (meters), and GDI fallback painting when the native renderer is absent.
* `NativeD3DRenderer`: an `IRenderBackend` that loads `iUI.Native.dll` with `LoadLibrary` (no import library, no P/Invoke) and calls its flat C ABI;
  the display-list conversion and dirty-rect handling are the portable, tested `native_commands`.
* Services: clipboard (with in-process fallback), open/save dialogs, message boxes, monitor work areas, cursors, GDI font list, and a
  DirectWrite text measurer that calls the native text exports so layout matches what the renderer draws.
* `Win32Platform::use()` registers all of it. `examples/hello_win32.cpp` is a runnable demo (transport, ruler + waveform, meters, knob, fader).

**What has and has not been verified.** The portable half (translator, native command ABI/layout, region parsing, window styles) is unit-tested.
The Windows-only sources were type-checked with `make hostcheck`, which compiles them against `tools/winshim/windows.h`, a declaration-only
stand-in for the SDK. That catches inconsistencies in the host's own code, but it cannot prove the real SDK accepts every call, and nothing
has been run on Windows. Treat the first MSVC/clang-cl build as the real compile, and the first launch as the real test: expect small
fixes (SDK type names, link libraries), then check DPI changes across monitors, modal dialogs, pen input and the renderer's device-loss recovery.

## Build and test

```
make test          # layer check, Windows-host type-check against the shim, then builds core, media and win32-pure against restricted include trees and runs all suites
cmake -S . -B out && cmake --build out && ctest --test-dir out     # on Windows this also builds the host and the hello_win32 example (the native DLL comes from native/windows)
```
Requires a C++20 compiler (verified here with g++ 13, `-Wall -Wextra` clean).
