# iUI (C++20)

Modular C++20 UI framework: domain-neutral, platform-neutral core (`iui_core`), domain stacks (`iui_media`, `iui_publishing`), and a Windows Win32 + Direct2D/DirectWrite connector (`iui_platform_win32`, `iui_platform_win32_host`, `native/windows`).

```
include/iui/<module>/   headers        src/<module>/   sources        tests/<layer>/   headless suites
core/            platform- and domain-neutral framework (base, property, visual, layout, text, styling,
                 animation, binding, commands, controls, docking, accessibility, rendering, window, platform contract)
media/           audio & video domain (time, audio, transport, video, parameters, lock-free threading)
publishing/      documents & graphics domain (units, rulers, color, canvas host, spelling, document dialogs & accessibility)
platform/win32/  Windows connector: pure part (translator, native command ABI, window styles) + host/ (HWND, Direct2D glue, services)
native/windows/  Direct3D 11 / Direct2D / DirectWrite native renderer DLL (`iUI.Native.dll`)
tools/           check_layers.py (architecture guard), port_manifest.py + gen_port.py, gen_icons.py, winshim/
docs/            PORTING_CHECKLIST.md (62/62 modules, 449 C# types), PORTING.md
```

## Building & Testing

```powershell
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

Architecture and manifest checks:

```powershell
python tools/check_layers.py
python tools/gen_port.py --check
```

On POSIX/MinGW toolchains, `make test` compiles each layer against a restricted include tree and runs all 6 test suites.

## Licensing

* **Public / open-source distribution:** Licensed under the **Luminiz Open Enhancement Licence, version 1.0 or any later version** (`SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later`); see [`LICENSE`](LICENSE). Use iUI in any application, open or closed, linked statically or dynamically. If you distribute a changed iUI, or run one as an online service, publish the changed iUI's source under the same licence. The questions and answers at the end of `LICENSE` cover the common cases.
* **Private / commercial repositories:** Commercially licensed by Luminiz Technologies Limited (`LicenseRef-Luminiz-Proprietary`). All rights reserved.
