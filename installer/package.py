"""Build the same zipapp from any checkout of this release."""
import json
import sys
import zipfile
from pathlib import Path

here = Path(__file__).resolve().parent
files = {}
for name in ('__main__.py', 'setup.py', 'transaction.py', 'image.py', 'branding.py',
             'boot_brand.py', 'boot/init', 'boot/splash.png', 'provision.sh'):
    files[name] = (here / name).read_bytes()

branded = set((here / 'brand-files.txt').read_text().splitlines())
payload = []
for scope in ('root', 'live'):
    tree = here.parent / scope
    for path in sorted(tree.rglob('*')):
        if not path.is_file() or '__pycache__' in path.parts or path.suffix == '.pyc':
            continue
        name = path.relative_to(tree).as_posix()
        files[scope + '/' + name] = path.read_bytes()
        payload.append(dict(scope=scope, name=name, mode=0o755 if path.stat().st_mode & 0o111 else 0o644,
                            brand=scope == 'live' or name in branded))
if branded - {entry['name'] for entry in payload if entry['scope'] == 'root'}:
    sys.exit('В манифесте оформления есть отсутствующие файлы')
files['payload.json'] = json.dumps(payload, sort_keys=True).encode()
with zipfile.ZipFile(Path(sys.argv[1]), 'w') as archive:
    for name in sorted(files):
        item = zipfile.ZipInfo(name, (2026, 12, 10, 0, 0, 0))
        item.compress_type = zipfile.ZIP_DEFLATED
        item.create_system = 3
        item.external_attr = 0o100644 << 16
        archive.writestr(item, files[name])
