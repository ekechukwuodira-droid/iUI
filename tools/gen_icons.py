#!/usr/bin/env python3
# SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later
# Copyright (c) 2026 Luminiz Technologies Limited.
"""Generates src/core/rendering/icons/icon_data.cpp from iUI_csharp/src/iUI.Core/Rendering/Icons.cs."""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CS_PATH = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(ROOT), 'iUI_csharp', 'src', 'iUI.Core', 'Rendering', 'Icons.cs')
OUT_PATH = os.path.join(ROOT, 'src', 'core', 'rendering', 'icons', 'icon_data.cpp')

src = open(CS_PATH, encoding='utf-8').read()

# Extract dictionary entries inside Map = new(...) { ... };
m = re.search(r'Dictionary<string,\s*IconDefinition>\s*Map\s*=.*?\{(.*?)\n    \};', src, re.S)
if not m:
    raise SystemExit('Could not find Icons Map in ' + CS_PATH)
body = m.group(1)

entries = []
# Split by `["name"] =`
parts = re.split(r'\["([^"]+)"\]\s*=\s*', body)
for i in range(1, len(parts), 2):
    name = parts[i]
    rhs = parts[i + 1]
    if rhs.lstrip().startswith('Layered('):
        layers = []
        for lm in re.finditer(r'new\s+IconLayer\("([^"]*)"\s*,\s*(0x[0-9A-Fa-f]+)(?:\s*,\s*(true|false))?(?:\s*,\s*([0-9.]+)f?)?(?:\s*,\s*(true|false))?\)', rhs):
            data = lm.group(1)
            color = lm.group(2)
            stroke = lm.group(3) or 'false'
            width = lm.group(4) or '1.3'
            evenodd = lm.group(5) or 'false'
            layers.append((data, color, stroke, width, evenodd))
        entries.append(('layered', name, layers))
    else:
        gm = re.match(r'\s*new\("([^"]*)"(?:\s*,\s*"([^"]*)")?(?:\s*,\s*"([^"]*)")?\)', rhs)
        if gm:
            stroke_p = gm.group(1) or ''
            fill_p = gm.group(2) or ''
            accent_p = gm.group(3) or ''
            entries.append(('glyph', name, (stroke_p, fill_p, accent_p)))

def esc(s):
    return s.replace('\\', '\\\\').replace('"', '\\"')

lines = [
    '// SPDX-License-Identifier: LicenseRef-LOEL-1.0-or-later',
    '// Auto-generated from iUI_csharp/src/iUI.Core/Rendering/Icons.cs by tools/gen_icons.py.',
    '#include "iui/core/rendering/icons/icons.hpp"',
    '#include <cctype>',
    '',
    'namespace iui {',
    'namespace detail {',
    '',
    'static std::string lower_key(std::string_view sv) {',
    '    std::string out(sv.size(), \'\\0\');',
    '    for (std::size_t i = 0; i < sv.size(); ++i)',
    '        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(sv[i])));',
    '    return out;',
    '}',
    '',
    'const std::unordered_map<std::string, IconDefinition>& icon_map() {',
    '    static const std::unordered_map<std::string, IconDefinition> map = [] {',
    '        std::unordered_map<std::string, IconDefinition> m;',
    f'        m.reserve({len(entries)});',
]

for kind, name, payload in entries:
    k = name.lower()
    if kind == 'glyph':
        sp, fp, ap = payload
        lines.append(f'        m.emplace("{esc(k)}", IconDefinition{{"{esc(sp)}", "{esc(fp)}", "{esc(ap)}", {{}}}});')
    else:
        litems = ', '.join(
            f'IconLayer{{"{esc(d)}", {c}u, {st}, {(w if "." in w else w + ".0")}f, {eo}}}'
            for (d, c, st, w, eo) in payload
        )
        lines.append(f'        m.emplace("{esc(k)}", IconDefinition{{"", "", "", {{{litems}}}}});')

lines += [
    '        return m;',
    '    }();',
    '    return map;',
    '}',
    '',
    'const std::vector<std::string>& icon_names() {',
    '    static const std::vector<std::string> names = {',
]
for _, name, _ in entries:
    lines.append(f'        "{esc(name)}",')
lines += [
    '    };',
    '    return names;',
    '}',
    '',
    '} // namespace detail',
    '} // namespace iui',
]

os.makedirs(os.path.dirname(OUT_PATH), exist_ok=True)
open(OUT_PATH, 'w', encoding='utf-8').write('\n'.join(lines) + '\n')
print(f'Generated {len(entries)} icons into {OUT_PATH}')
