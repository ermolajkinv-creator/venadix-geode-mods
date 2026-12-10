from pathlib import Path
import shutil,json,subprocess,re,os
def run(*a,**kw): return subprocess.run(a,check=True,**kw)
base=Path.cwd()
st=Path('stage/winter')
for d in ('media','pkgs'): (st/d).mkdir(parents=True,exist_ok=True)
for d in ('root','live'):
 shutil.copytree(Path('project')/d,st/d,dirs_exist_ok=True)
for item in json.load(open('all-media.json')):
 p=st/'media'/item['file']
 with p.open('wb') as f:f.truncate(item['size'])
 (p).chmod(0o755 if item['file'].endswith('.AppImage') else 0o644)
shutil.copy2('assets/Sober.flatpak',st/'media')
for item in json.load(open('packages-lock.json')):
 p=st/'pkgs'/item['file']
 with p.open('wb') as f:f.truncate(item['size'])
 shutil.copyfile('pkgs/'+p.name+'.sig',str(p)+'.sig')
for p in [st]+list(st.rglob('*')):
 if p.is_dir():p.chmod(0o755)
 elif p.is_file():p.chmod(0o755 if p.stat().st_mode & 0o111 else 0o644)
init=Path('project/init')
(init/'config').write_text(Path('boot/regular.img.config').read_text()+'LATEHOOKS="$LATEHOOKS winter"\n')
assert Path('boot/regular.img.config').read_bytes()==Path('boot/lts.img.config').read_bytes()
with open('boot/addon.cpio','wb') as f:run('cpio','--quiet','-o','-H','newc','--owner=0:0',input=b'config\nhooks\nhooks/winter\n',stdout=f,cwd=init)
maps=['-map',str(st),'/winter']
for stem,name in [('regular','initramfs-linux-cachyos.img'),('lts','initramfs-linux-cachyos-lts.img')]:
 dest=Path('boot')/(stem+'.patched')
 with dest.open('wb') as f:
  for src in [Path('boot')/(stem+'.img'),Path('boot/addon.cpio')]:
   with src.open('rb') as s:shutil.copyfileobj(s,f)
 maps+=['-map',str(dest),'/arch/boot/x86_64/'+name]
for sub in ['grub/grub.cfg','grub/loopback.cfg','syslinux/archiso_sys-linux.cfg']:
 src=Path('boot')/sub;dst=Path('stage')/src.name
 s=src.read_text().replace('copytoram=auto','copytoram=n').replace('menuentry "CachyOS','menuentry "WinterOS').replace('Welcome to CachyOS $CACHYOS_VERSION','WinterOS 0.1 / CachyOS $CACHYOS_VERSION').replace('MENU LABEL CachyOS','MENU LABEL WinterOS')
 if sub.endswith('loopback.cfg'):s=s.replace('vmlinuz-linux-cachyos-lts','vmlinuz-linux-cachyos',1).replace('initramfs-linux-cachyos-lts.img','initramfs-linux-cachyos.img',1)
 if sub.startswith('syslinux'):s=s.replace('vmlinuz-linux-cachyos-lts','vmlinuz-linux-cachyos',1).replace('initramfs-linux-cachyos-lts.img','initramfs-linux-cachyos.img',1)
 dst.write_text(s);dst.chmod(0o644);maps+=['-map',str(dst),'/boot/'+sub]
iso='WinterOS-0.1-x86_64.iso'
with open('master.log','w') as log:
 p=subprocess.Popen(['xorriso','-indev','stock.iso','-outdev','stdio:/dev/fd/1','-uid','0','-gid','0',*maps,'-boot_image','any','replay','-volume_date','uuid','2026112210413100','-commit','-end'],stdout=subprocess.PIPE,stderr=log)
 with p.stdout as s:run('dd','bs=1M','iflag=fullblock','conv=sparse','of='+iso,'status=none',stdin=s)
 if p.wait()!=0: raise ValueError('xorriso failed: see master.log')
with open('final-layout','w') as f:run('xorriso','-indev',iso,'-pvd_info','-report_el_torito','plain','-report_system_area','plain','-find','/','-type','f','-exec','report_lba','--',stdout=f,stderr=subprocess.DEVNULL)
