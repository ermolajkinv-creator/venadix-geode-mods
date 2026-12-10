from pathlib import Path
import sys
import zipfile
from image import LIVE

here = Path(__file__).resolve().parent
dest = Path(sys.argv[1])
with zipfile.ZipFile(dest, 'w', compression=zipfile.ZIP_DEFLATED) as z:
    for name in ('__main__.py','setup.py','transaction.py','image.py','boot/init','provision.sh'):
        z.write(here / name, name)
    for name in LIVE:
        z.write(here.parent/'live'/name, 'live/'+name)
