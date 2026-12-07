#!/usr/bin/env python3
# SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
# Copyright (c) 2026 Luminiz Technologies Limited.
"""
Architecture guard for the C++ port (no compiler needed; the Makefile additionally compiles each layer against a restricted include tree).

  1. core and media are platform-neutral: no OS / toolkit headers, no OS-specific tokens.
  2. layering by #include:  core -> (standard library only);  media, publishing -> core;  platform/* -> core.
     A domain never includes a connector or another domain; a connector never includes a domain.
  3. module order: every header lives in a module (tools/port_manifest.py) and may include only headers of its own module
     or of modules in its declared dependencies (transitively). Applies to core and media headers.
"""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import port_manifest as pm

ROOT = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
ALLOWED = {            # layer -> iui layers it may include
    'core':   {'core'},
    'media':  {'core', 'media'},
    'publishing': {'core', 'publishing'},
    'platform': {'core', 'platform'},
}
FORBIDDEN_HEADERS = re.compile(r'<(windows\.h|winsock2?\.h|d3d\w*\.h|dxgi\w*\.h|dwrite\w*\.h|shellapi\.h|X11/\S+|Cocoa/\S+|objc/\S+|gtk/\S+|QtCore\S*|QtWidgets\S*|unistd\.h|sys/\S+)>')
FORBIDDEN_TOKENS = re.compile(r'\b(HWND|HINSTANCE|LRESULT|WPARAM|LPARAM|WM_[A-Z_]+|CreateWindowEx\w*|DllImport|__declspec)\b')
INC = re.compile(r'#\s*include\s*[<"]([^>"]+)[>"]')

def layer_of(path):
    rel = os.path.relpath(path, ROOT).replace(os.sep, '/')
    for part in ('core', 'media', 'publishing'):
        if f'/{part}/' in '/' + rel or rel.startswith(('include/iui/' + part, 'src/' + part)): return part
    if 'platform/' in rel: return 'platform'
    return None

def strip(src):
    src = re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'), src, flags=re.S)
    return re.sub(r'//[^\n]*', '', src)

# ---- module graph (transitive closure of the manifest's deps)
MODS = {m['id']: m for m in pm.MODULES}
def closure(i, seen=None):
    seen = set() if seen is None else seen
    for d in MODS[i]['deps']:
        if d not in seen: seen.add(d); closure(d, seen)
    return seen
CLOSURE = {i: closure(i) for i in MODS}
def module_of_dir(rel_dir):
    """longest manifest id that is a prefix of this folder (rel_dir like 'core/input/types')"""
    best = None
    for i in MODS:
        if rel_dir == i or rel_dir.startswith(i + '/'):
            if best is None or len(i) > len(best): best = i
    return best

problems, count = [], 0
for base in ('include', 'src'):
    for dp, _, fs in os.walk(os.path.join(ROOT, base)):
        for f in fs:
            if not f.endswith(('.hpp', '.cpp', '.h')): continue
            p = os.path.join(dp, f); layer = layer_of(p)
            if layer is None: continue
            count += 1
            text = strip(open(p, encoding='utf-8').read())
            for m in INC.finditer(text):
                inc = m.group(1)
                line = text.count('\n', 0, m.start()) + 1
                if FORBIDDEN_HEADERS.search(f'<{inc}>') and layer in ('core', 'media'):
                    problems.append(f'{os.path.relpath(p, ROOT)}:{line}: platform header <{inc}> in the platform-neutral layer "{layer}"')
                if base == 'include' and layer in ('core', 'media'):
                    inc_dir = os.path.dirname(inc[len('iui/'):]) if inc.startswith('iui/') else None
                    here = module_of_dir(os.path.dirname(os.path.relpath(p, os.path.join(ROOT, 'include', 'iui')).replace(os.sep, '/')))
                    there = module_of_dir(inc_dir) if inc_dir else None
                    if here is None: problems.append(f'{os.path.relpath(p, ROOT)}: header is not inside any module of tools/port_manifest.py')
                    elif there and there != here and there not in CLOSURE[here] and inc.startswith(('iui/core/', 'iui/media/')):
                        problems.append(f'{os.path.relpath(p, ROOT)}:{line}: module "{here}" must not include module "{there}" ("{inc}"); add the dependency to the manifest if it is intended')
                mm = re.match(r'iui/(core|media|platform|publishing)/', inc)
                if mm and mm.group(1) not in ALLOWED[layer]:
                    problems.append(f'{os.path.relpath(p, ROOT)}:{line}: layer "{layer}" must not include "{inc}"')
            if layer in ('core', 'media'):
                for m in FORBIDDEN_TOKENS.finditer(text):
                    problems.append(f'{os.path.relpath(p, ROOT)}:{text.count(chr(10), 0, m.start()) + 1}: platform token "{m.group(0)}" in layer "{layer}"')
for pr in problems: print(pr)
print(f'checked {count} files: ' + (f'{len(problems)} violation(s)' if problems else 'no violations'))
sys.exit(1 if problems else 0)
