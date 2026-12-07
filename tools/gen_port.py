#!/usr/bin/env python3
# SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
# Copyright (c) 2026 Luminiz Technologies Limited.
"""
Generates, from tools/port_manifest.py:
  * docs/PORTING_CHECKLIST.md        the dependency-ordered porting checklist
  * include/iui/<module>/ and src/<module>/   an (empty) folder for every unported module, each with a .gitkeep note
  * a coverage check: every public C# type must be assigned to exactly one module

Usage:  python3 tools/gen_port.py [--cs <path to C# solution src/>] [--check]
  --cs     re-reads the C# solution and refreshes tools/cs_inventory.json (otherwise the cached JSON is used)
  --check  only validate (manifest graph + coverage + folders); write nothing; exit 1 on a problem
"""
import json, os, sys, collections
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import port_manifest as pm
from cs_inventory import inventory

args = sys.argv[1:]; check_only = '--check' in args
cache = os.path.join(HERE, 'cs_inventory.json')
if '--cs' in args:
    inv = inventory(args[args.index('--cs') + 1]); json.dump({k: [v[0], v[1], v[2]] for k, v in inv.items()}, open(cache, 'w'), indent=1, sort_keys=True)
inv = {k: (v[0], v[1], v[2]) for k, v in json.load(open(cache)).items()}

mods = {m['id']: m for m in pm.MODULES}
problems = []
if len(mods) != len(pm.MODULES): problems.append('duplicate module ids')
for m in pm.MODULES:
    for d in m['deps']:
        if d not in mods: problems.append(f'{m["id"]}: unknown dependency {d}')
    m.setdefault('gaps', []); m.setdefault('notes', ''); m.setdefault('cpp_note', '')

# ---- levels (topological) + cycle check
level = {}
def lv(i, stack=()):
    if i in stack: problems.append('dependency cycle: ' + ' -> '.join(stack + (i,))); return 0
    if i not in level:
        pend = [d for d in mods[i]['deps'] if d in mods and mods[d]['status'] == 'todo']
        level[i] = 0 if not pend else 1 + max(lv(d, stack + (i,)) for d in pend)
    return level[i]
for i in mods: lv(i)

# ---- C# coverage
assigned = collections.defaultdict(list)          # (file, type) -> [modules]
share = collections.defaultdict(float)            # module -> approx KB
for m in pm.MODULES:
    for spec in m['files']:
        f, _, ts = spec.partition('::')
        if f not in inv: problems.append(f'{m["id"]}: C# file not found: {f}'); continue
        names, size, spans = inv[f]
        chosen = names if not ts else ts.split(',')
        for t in chosen:
            if t not in names: problems.append(f'{m["id"]}: {f} has no type {t}')
            assigned[(f, t)].append(m['id'])
        if names: share[m['id']] += sum(spans.get(c, 0) for c in chosen) / 1024
        else: share[m['id']] += size / 1024
unassigned, dup = [], []
total_types = 0
for f, (names, size, _sp) in sorted(inv.items()):
    for t in names:
        total_types += 1
        n = len(assigned.get((f, t), []))
        if n == 0: unassigned.append(f'{f}::{t}')
        if n > 1: dup.append(f'{f}::{t} -> {assigned[(f, t)]}')
for u in unassigned: problems.append('unassigned C# type: ' + u)
for d in dup: problems.append('type assigned twice: ' + d)

def types_of(m):
    out = []
    for spec in m['files']:
        f, _, ts = spec.partition('::')
        if f in inv: out += (ts.split(',') if ts else inv[f][0])
    return out

# ---- C++ files currently in each module folder (non-recursive)
def cpp_files(i):
    r = []
    for base, ext in (('include/iui', ('.hpp', '.h')), ('src', ('.cpp', '.hpp'))):
        d = os.path.join(ROOT, base, i)
        if os.path.isdir(d): r += sorted(f'{base}/{i}/{f}' for f in os.listdir(d) if f.endswith(ext))
    return r

# ---- folders: create every module folder; unported ones stay empty
def want_folder(i, status):
    for base in ('include/iui', 'src'):
        d = os.path.join(ROOT, base, i)
        has_code = os.path.isdir(d) and any(f.endswith(('.hpp', '.h', '.cpp')) for f in os.listdir(d))
        if status == 'done' or has_code:
            continue
        if not os.path.isdir(d):
            problems.append(f'missing folder {base}/{i}') if check_only else None
        if not check_only:
            os.makedirs(d, exist_ok=True)
            note = os.path.join(d, '.gitkeep')
            if base == 'include/iui':
                m = mods[i]
                lines = [f'module: {i}   (NOT PORTED YET: keep this folder empty until the code lands)',
                         'C# source: ' + (', '.join(m['files']) if m['files'] else '(no single C# file; see notes)'),
                         'depends on: ' + (', '.join(m['deps']) if m['deps'] else '(nothing)')]
                if m['notes']: lines.append('notes: ' + m['notes'])
                open(note, 'w').write('\n'.join(lines) + '\n')
            else:
                open(note, 'w').write('')
for m in pm.MODULES:
    want_folder(m['id'], m['status'])

# ---- statistics
def kb(m): return share.get(m['id'], 0.0)
tot_kb = sum(kb(m) for m in pm.MODULES)
w_done = sum(kb(m) for m in pm.MODULES if m['status'] == 'done') + sum(
    kb(m) * (1 - len(m['gaps']) / max(1, len(types_of(m)))) for m in pm.MODULES if m['status'] == 'partial')
n_types_gap = sum(len(m['gaps']) for m in pm.MODULES)
by_status = collections.Counter(m['status'] for m in pm.MODULES)

# ---- waves for the work still to do
work = [m for m in pm.MODULES if m['status'] != 'done']
need_gaps = [m for m in work if m['status'] == 'partial']
todo = [m for m in work if m['status'] == 'todo']
levels = sorted({level[m['id']] for m in todo})
wave_of = {l: n + 1 for n, l in enumerate(levels)}

def link(i): return f'`{i}`'
def box(done): return '[x]' if done else '[ ]'

def module_block(m, wave_label=None):
    ico = {'done': 'DONE', 'partial': 'PARTIAL', 'todo': 'TODO'}[m['status']]
    L = [f'#### {link(m["id"])}  ·  {ico}  ·  ≈{kb(m):.0f} KB of C#']
    if m['files']: L.append('- C# source: ' + '; '.join(f'`{s}`' for s in m['files']))
    L.append('- depends on: ' + ('(nothing)' if not m['deps'] else '') + (', '.join(link(d) for d in m['deps'] if d not in pm.UI_BASE or m['id'].startswith('core/controls') is False)
                                  if not (set(pm.UI_BASE) <= set(m['deps'])) else
                                  'the common UI base (' + str(len(pm.UI_BASE)) + ' lower modules, see manifest) + ' +
                                  (', '.join(link(d) for d in m['deps'] if d not in pm.UI_BASE) or 'nothing more')))
    if m['status'] != 'todo' and cpp_files(m['id']): L.append('- C++ today: ' + (m['cpp_note'] if m['cpp_note'] else ', '.join(f'`{os.path.basename(p)}`' for p in cpp_files(m['id']))))
    ts = types_of(m)
    if ts:
        L.append('- types to port:' if m['status'] == 'todo' else '- types (ticked = covered by the C++ port; unticked = gap):')
        L.append('  ' + '  '.join(f'- {box(m["status"] != "todo" and t not in m["gaps"])} {t}' for t in ts).replace('  - [', '\n  - [').lstrip())
    if m['notes']: L.append('- notes: ' + m['notes'])
    return '\n'.join(L)

doc = []
doc.append('# iUI C++ porting checklist (generated from `tools/port_manifest.py`)\n')
doc.append('Reference: the C# solution `iUI_restructured` (5 projects, 127 `.cs` files). Target: this C++20 codebase. '
           '**C++ is the primary codebase;** the C# solution is the specification, not a parallel product.\n')
doc.append('Regenerate after changing the manifest: `python3 tools/gen_port.py` (add `--cs <path to C# src>` to refresh the type inventory). '
           '`python3 tools/gen_port.py --check` validates the graph, the coverage and the folders.\n')
doc.append('## 1. Where things stand\n')
doc.append('| | modules | notes |\n|---|---|---|')
doc.append(f'| done | {by_status["done"]} | ported and covered by the 428 headless C++20 checks across 6 test suites |')
doc.append(f'| partial | {by_status["partial"]} | ported, with {n_types_gap} named C# types still missing (wave 0) |')
doc.append(f'| todo | {by_status["todo"]} | folder exists and is empty |')
doc.append(f'| **total** | **{len(pm.MODULES)}** | covering **{total_types} C# types**, every one assigned to exactly one module |\n')
doc.append(f'By C# source volume (≈{tot_kb:.0f} KB assigned) roughly **{100 * w_done / tot_kb:.0f}%** is ported. '
           'The remainder is dominated by controls (≈' + f'{sum(kb(m) for m in todo if m["id"].startswith("core/controls")):.0f} KB), '
           'Publishing (≈' + f'{sum(kb(m) for m in todo if m["id"].startswith("publishing")):.0f} KB), rendering extras and docking.\n')
doc.append('Legend: *ticked type* = present in C++ (per `docs/PORTING.md`, matched by name; verify when you touch the module); '
           '*unticked* = missing. Statuses of partial modules come from a name search of the C++ tree, so treat them as leads.\n')

doc.append('## 2. Rules that apply to every module\n')
doc.append('1. **Layering** (enforced by `make check`): `core` -> standard library only; `media`, `publishing`, `platform/*` -> `core` only; '
           'a domain never includes a connector or another domain.\n'
           '2. **Module order inside core** (also enforced): a header may include only modules listed in its manifest `deps` (transitively). '
           'A `.cpp` is held to the layer rule only, because `Visual` and `Window` are circular at implementation level.\n'
           '3. **Each module = its own folder** `include/iui/<id>/` + `src/<id>/`, one test file per module under `tests/<layer>/` as modules land.\n'
           '4. **Translation conventions** (from `docs/PORTING.md`): `Event<Args&>` for events; containers own children via `unique_ptr`; UTF-8 `std::string` text; '
           'animation through `wants_tick()` / `Window::tick_all(dt)`; real-time audio talks to the UI only through `LevelBridge` / `SpscRing`.\n'
           '5. **Definition of done for a module:** headers + sources in the folder, C# types ticked, the matching C# tests ported and passing, `make test` green, '
           'manifest status flipped to `done`, `gen_port.py` re-run.\n')

# critical path
if todo:
    top = max(todo, key=lambda m: level[m['id']])
    chain = [top['id']]
    while True:
        pend = [d for d in mods[chain[-1]]['deps'] if d in mods and mods[d]['status'] == 'todo' and level[d] == level[chain[-1]] - 1]
        if not pend: break
        chain.append(sorted(pend)[0])
    doc.append('**Critical path** (the longest chain of unported dependencies, so the order that cannot be parallelised): ' + ' -> '.join(link(c) for c in reversed(chain)) + '. '
               'Everything in the same wave can be done in parallel; start the longest chain first.\n')
else:
    doc.append('**All modules ported!** No remaining todo waves.\n')
doc.append('## 3. Decisions to make before the dependent waves\n')
doc.append('| decision | blocks | recommendation |\n|---|---|---|')
doc.append('| Property system: port `DependencyProperty` (inheritance, change callbacks) or use typed members + an inherit helper | styling, binding, animation, every control | Decide first. A light typed-property template with an optional inherited flag covers FontFamily/FontSize/Foreground inheritance without a registry. |')
doc.append('| Rendering: keep `Visual::render()` or port `DisplayListBuilder` type-switch | `core/rendering/renderers`, templates | Keep `render()`; port only diagnostics and the renderer registry needed by templates. |')
doc.append('| JSON library (docking layout, workspaces) | `docking/model`, `commands/workspace` | One small header-only library, chosen once, kept inside `core`. |')
doc.append('| Text engine depth (shaping, bidi, IME) | `layout/text_layout`, `controls/text` | Port the C# `TextLayoutEngine` behaviour first (UTF-8 aware); platform shaping stays behind `IShapedTextMeasurer`. |')
doc.append('| Icons: 1,270 lines of C# data | `rendering/icons` | Generate a constexpr table from the C# source with a script instead of hand-porting. |\n')

doc.append('## 4. Porting order\n')
doc.append('### Wave 0: finish what is half-done (small, do first)\n')
for m in need_gaps: doc.append(module_block(m) + '\n')
doc.append('Plus the one non-code task here: the **first real Windows build** of `platform/win32/host` (see its notes above).\n')
for l in levels:
    doc.append(f'### Wave {wave_of[l]}\n')
    ms = sorted([m for m in todo if level[m['id']] == l], key=lambda m: m['id'])
    doc.append('Can run in parallel: ' + ', '.join(link(m['id']) for m in ms) + '\n')
    for m in ms: doc.append(module_block(m) + '\n')

doc.append('## 5. Already ported (reference)\n')
for m in sorted([m for m in pm.MODULES if m['status'] == 'done'], key=lambda m: m['id']): doc.append(module_block(m) + '\n')

doc.append('## 6. Folder map of this codebase (status per module)\n')
tree = ['```', 'iui/']
for sub, label in (('include/iui', 'include/iui'),):
    pass
def tree_lines():
    ids = sorted(mods)
    paths = collections.defaultdict(set)
    for i in ids:
        parts = i.split('/')
        for k in range(1, len(parts) + 1): paths['/'.join(parts[:k - 1])].add('/'.join(parts[:k]))
    out = []
    def walk(p, indent):
        kids = sorted(paths.get(p, ()))
        for k in kids:
            name = k.split('/')[-1]
            tag = ''
            if k in mods: tag = {'done': '  [done]', 'partial': '  [partial]', 'todo': '  [empty: todo]'}[mods[k]['status']]
            out.append('    ' * indent + name + '/' + tag); walk(k, indent + 1)
    walk('', 1); return out
tree += tree_lines() + ['```', '', 'Each module path above exists twice: `include/iui/<path>/` (headers) and `src/<path>/` (sources).']
doc.append('\n'.join(tree) + '\n')

doc.append('## 7. Coverage statement\n')
doc.append(f'All {total_types} public/internal C# types in the 5 projects are assigned to exactly one module '
           f'(`gen_port.py --check` fails otherwise). Not covered by the manifest on purpose: the native renderer DLL '
           '(`native/windows`, shared by both codebases through its C ABI), `GlobalUsings.cs`, and the C# test projects '
           '(their cases are ported module by module).\n')

if check_only:
    for p in problems: print('PROBLEM:', p)
    print(f'{len(mods)} modules, {total_types} C# types, {len(problems)} problem(s)')
    sys.exit(1 if problems else 0)
if problems:
    for p in problems: print('PROBLEM:', p)
    sys.exit(1)
os.makedirs(os.path.join(ROOT, 'docs'), exist_ok=True)
open(os.path.join(ROOT, 'docs', 'PORTING_CHECKLIST.md'), 'w').write('\n'.join(doc))
print(f'{len(mods)} modules, {total_types} C# types, waves: {len(levels)}; ported ≈{100 * w_done / tot_kb:.0f}%')
