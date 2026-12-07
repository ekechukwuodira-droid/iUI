// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// dllmain.cpp
// Standard DLL entry point. Nothing framework-specific happens here on
// purpose -- COM objects are created lazily via the exported factories, not
// at load time, so there is no per-thread/per-process global state to set
// up or tear down.

#include <windows.h>

BOOL APIENTRY DllMain(HMODULE /*hModule*/, DWORD reasonForCall, LPVOID /*reserved*/)
{
    switch (reasonForCall)
    {
    case DLL_PROCESS_ATTACH:
    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
    case DLL_PROCESS_DETACH:
        break;
    }
    return TRUE;
}
