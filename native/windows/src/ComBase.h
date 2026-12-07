// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// ComBase.h
// Minimal, ATL-free IUnknown ref-counting helper. Deliberately not pulling
// in ATL/WRL — the framework's native core has exactly a handful of COM
// classes, so a small hand-rolled base keeps the dependency surface (and
// build time) minimal. QueryInterface dispatch for each class is written
// explicitly in that class's .cpp rather than via a generic map, since with
// only 1-2 interfaces per class a table adds indirection without saving
// meaningful code.

#pragma once

#include <windows.h>
#include <atomic>

namespace iui {

class ComRefCounted
{
public:
    ComRefCounted() : m_refCount(1) {}
    virtual ~ComRefCounted() = default;

protected:
    ULONG AddRefImpl()
    {
        return static_cast<ULONG>(++m_refCount);
    }

    ULONG ReleaseImpl()
    {
        ULONG result = static_cast<ULONG>(--m_refCount);
        if (result == 0)
        {
            delete this;
        }
        return result;
    }

private:
    std::atomic<LONG> m_refCount;
};

} // namespace iui
