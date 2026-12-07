#!/usr/bin/env python3
# SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
# Copyright (c) 2026 Luminiz Technologies Limited.
"""Lists every type declared in the C# reference solution: {relative file: [type names]} (nested types included)."""
import os, re, sys, json
DECL = re.compile(r'(?<![\w.])(?:public|internal)\s+(?:(?:static|sealed|abstract|partial|readonly|unsafe|ref)\s+)*'
                  r'(class|struct|interface|enum|record\s+struct|record\s+class|record|delegate\s+[\w<>\[\]?,. ]+?)\s+([A-Za-z_]\w*)')
def inventory(src_root):
    inv = {}
    for dp, _, fs in os.walk(src_root):
        for f in sorted(fs):
            if not f.endswith('.cs'): continue
            p = os.path.join(dp, f); rel = os.path.relpath(p, src_root).replace(os.sep, '/')
            text = open(p, encoding='utf-8-sig').read()
            text = re.sub(r'/\*.*?\*/', '', text, flags=re.S); text = re.sub(r'//[^\n]*', '', text)
            names, spans = [], {}
            ms = list(DECL.finditer(text))
            for k, m in enumerate(ms):
                name = m.group(2)
                end = ms[k + 1].start() if k + 1 < len(ms) else len(text)
                spans[name] = spans.get(name, 0) + (end - m.start())          # bytes up to the next declaration
                if name not in names: names.append(name)
            inv[rel] = (names, os.path.getsize(p), spans)
    return inv
if __name__ == '__main__':
    inv = inventory(sys.argv[1])
    for k, (v, sz, _) in sorted(inv.items()): print(f'{k} [{sz//1024}KB]: {" ".join(v)}')
