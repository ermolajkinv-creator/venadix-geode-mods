from pathlib import Path
import json,shutil,zipfile,os
dest=Path('/workspace/shared/downloads')
kit=dest/'WinterOS-0.1-download.pyz'
tmp=kit.with_suffix('.pyz.partial')
shutil.copyfile('recipe-payload.zip',tmp)
with zipfile.ZipFile(tmp,'a',zipfile.ZIP_DEFLATED) as z:
 z.write('rebuild.py','__main__.py')
 z.write('recipe-final.json','manifest.json')
 z.write('project/README.md','README.md')
tmp.replace(kit)
with zipfile.ZipFile(dest/'WinterOS-0.1-source.zip','w',zipfile.ZIP_DEFLATED) as z:
 for p in Path('project').rglob('*'):
  if p.is_file():z.write(p,str(p.relative_to('project')))
 for name in ['master.py','split-image.py','rebuild.py','hydrate.py','resolve.py','downloads.py','packages-lock.json','all-media.json','kit.py']:
  z.write(name,'build/'+name)
shutil.copyfile('WinterOS-0.1-x86_64.iso.sha256',dest/'WinterOS-0.1-x86_64.iso.sha256')
print(kit,kit.stat().st_size)
