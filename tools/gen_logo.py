#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""iWinter's folded W and polar star. The legacy SVG filenames are build inputs."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
facets = [
    ('#C4F9FF','M22,36 L34,36 L46,71 L39,76 Z'),
    ('#56B7FF','M39,76 L54,42 L61,51 L50,76 Z'),
    ('#C4F9FF','M54,42 L68,61 L69,76 L58,76 L49,53 Z'),
    ('#5FE7DC','M58,76 L74,36 L86,36 L69,76 Z'),
    ('#FFFFFF','M54,23 L56.8,29.2 L63,32 L56.8,34.8 L54,41 L51.2,34.8 L45,32 L51.2,29.2 Z')
]
for kind in ['foreground','monochrome']:
    paths = '\n'.join('    <path android:fillColor="%s" android:pathData="%s" />' %
                      (c if kind == 'foreground' else '#FFFFFF', p) for c,p in facets)
    (root/f'app/res/drawable/ic_launcher_{kind}.xml').write_text(f'''<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<vector xmlns:android="http://schemas.android.com/apk/res/android"
    android:width="108dp" android:height="108dp" android:viewportWidth="108" android:viewportHeight="108">
{paths}
</vector>
''')
for kind in ['logo','boot']:
    svg = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 108 108" width="512" height="512">'
    svg += '<rect width="108" height="108" rx="23" fill="#081935"/><g>'
    if kind == 'boot':
        svg += '<animate attributeName="opacity" values="0;1" dur="0.6s" fill="freeze"/>'
    svg += ''.join(f'<path fill="{c}" d="{p}"/>' for c,p in facets)
    (root/f'assets/idroid-{kind}.svg').write_text(svg+'</g></svg>\n')
