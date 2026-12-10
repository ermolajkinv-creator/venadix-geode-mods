from pathlib import Path
import hashlib,os,re,json,zipfile
def layout(filename):
 r={}
 for lba,size,path in re.findall(r"^File data lba:\s*\d+ ,\s*(\d+) ,\s*\d+ ,\s*(\d+) , '(.*)'$",Path(filename).read_text(),re.M):
  r[path]=(2048*int(lba),int(size))
 return r
iso=Path('WinterOS-0.1-x86_64.iso'); old=layout('orig-layout');new=layout('final-layout')
origin='https://deac-riga.dl.sourceforge.net/project/cachyos-arch/gui-installer/desktop/261122/cachyos-desktop-linux-261122.iso'
a=Path('stock.iso').open('rb');b=iso.open('rb')
chunks=[]; networks=[]; occupied=set()
def subhash(f,pos,length):
 h=hashlib.sha256();f.seek(pos)
 while length:
  data=f.read(min(length,4*1024**2));assert data;length-=len(data);h.update(data)
 return h.hexdigest()
for it in json.load(open('all-media.json'))+json.load(open('packages-lock.json')):
 ispkg='n' in it
 path=('/winter/pkgs/' if ispkg else '/winter/media/')+it['file']
 offset,size=new[path];assert size==it['size']
 urls=it['urls'] if not ispkg else [it['url'],'https://archive.archlinux.org/packages/'+it['n'][0]+'/'+it['n']+'/'+it['file']]
 networks.append(dict(offset=offset,size=size,name=it['file'],urls=urls,sha=it['sha']))
 occupied.add((offset,size))
for path,(dest,limit) in new.items():
 if path not in old:continue
 src,sz=old[path]
 if sz<256*1024 or sz>limit or (dest,sz) in occupied:continue
 if path.endswith('/airootfs.sfs'):
  digest=Path('temp/base.sha512').read_text().split()[0]
 else:
  digest=subhash(a,src,sz)
  if digest!=subhash(b,dest,sz):continue
 chunks.append(dict(offset=dest,source=src,size=sz,sha=digest,name=path));occupied.add((dest,sz))
lits=[]; pos=0
for off,sz in sorted(occupied):
 assert off>=pos,(off,pos)
 if off>pos:lits.append([pos,off-pos])
 pos=off+sz
if iso.stat().st_size>pos:lits.append([pos,iso.stat().st_size-pos])
info=dict(size=iso.stat().st_size,name=iso.name,base=origin,base_size=3230695424,stock=chunks,downloads=networks,literals=lits)
Path('recipe.json').write_text(json.dumps(info,ensure_ascii=False))
print('ISO',info['size'],'from base',sum(x['size'] for x in chunks),'downloads',sum(x['size'] for x in networks),'literal',sum(m for _,m in lits))
with zipfile.ZipFile('recipe-payload.zip','w',zipfile.ZIP_DEFLATED,compresslevel=5) as z:
 with z.open('literal.bin','w',force_zip64=True) as f:
  for pos,length in lits:
   b.seek(pos)
   while length:
    data=b.read(min(length,2**20));assert data;length-=len(data);f.write(data)
