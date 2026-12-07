// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
// Copyright (c) 2026 Luminiz Technologies Limited.
// Wave 7: parser for the managed PathData text form (M, L, C, Q, A, Z with absolute coordinates).
// Pure C++ so it can be unit-tested off Windows; PathCommands.cpp turns the segments into D2D geometry.
#pragma once
#include <cstdlib>
#include <string>
#include <vector>
namespace iui {
struct PathSegment {
    char op;          // 'M','L','C','Q','A','Z'
    float a[7];       // arguments (M/L: x y; C: x1 y1 x2 y2 x y; Q: x1 y1 x y; A: rx ry rot large sweep x y)
};
inline int PathArgCount(char op) {
    switch (op) { case 'M': case 'L': return 2; case 'C': return 6; case 'Q': return 4; case 'A': return 7; case 'Z': return 0; default: return -1; }
}
/// Parses path text. Returns false (with whatever parsed so far in out) on malformed input.
inline bool ParsePathData(const char* text, std::vector<PathSegment>& out) {
    out.clear();
    if (!text) return false;
    const char* p = text;
    auto skip = [&] { while (*p == ' ' || *p == ',' || *p == '\t' || *p == '\n' || *p == '\r') ++p; };
    for (;;) {
        skip();
        if (!*p) return true;
        char op = *p++;
        int n = PathArgCount(op);
        if (n < 0) return false;
        PathSegment s{}; s.op = op;
        for (int i = 0; i < n; ++i) {
            skip();
            char* end = nullptr;
            s.a[i] = std::strtof(p, &end);
            if (end == p) return false;
            p = end;
        }
        out.push_back(s);
    }
}
}
