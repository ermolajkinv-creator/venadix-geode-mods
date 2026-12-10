"""Build the identical zipapp from a checkout regardless of the host's umask or mtimes."""
from pathlib import Path
import sys
import zipfile
from image import LIVE

here = Path(__file__).resolve().parent
dest = Path(sys.argv[1])
files = [(here / name, name) for name in
         ('__main__.py', 'setup.py', 'transaction.py', 'image.py', 'boot/init', 'provision.sh')]
files.extend((here.parent/'live'/name, 'live/'+name) for name in LIVE)
with zipfile.ZipFile(dest, 'w') as archive:
    for source, name in files:
        item = zipfile.ZipInfo(name, (2026, 12, 10, 0, 0, 0))
        item.compress_type = zipfile.ZIP_DEFLATED
        item.create_system = 3
        item.external_attr = 0o100644 << 16
        archive.writestr(item, source.read_bytes())
