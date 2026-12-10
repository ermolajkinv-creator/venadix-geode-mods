import os,json,hashlib,time,concurrent.futures,urllib.request
from pathlib import Path
r=json.load(open('recipe.json'));p=Path(r['name'])
fd=os.open(p,os.O_RDWR)
def digest(pos,n,algorithm):
 h=hashlib.new(algorithm)
 while n:
  data=os.pread(fd,min(n,4*1024**2),pos); assert data
  pos+=len(data);n-=len(data);h.update(data)
 return h.hexdigest()
for it in r['downloads']:
 name=it['name'];src=Path('pkgs' if name.endswith('.pkg.tar.zst') else 'assets')/name
 off=it['offset'];size=it['size']
 if src.exists():
  h=hashlib.sha256();pos=0
  with src.open('rb') as f:
   while d:=f.read(4*1024**2):
    assert os.pwrite(fd,d,off+pos)==len(d);pos+=len(d);h.update(d)
  if pos!=size or h.hexdigest()!=it['sha']:raise ValueError(name)
  assert digest(off,size,'sha256')==it['sha']
  src.unlink()
 else:assert digest(off,size,'sha256')==it['sha']
print('packages and media verified',flush=True)
cs=8*1024**2
big=next(b for b in r['stock'] if b['name'].endswith('/airootfs.sfs'))
def block(k):
 relative=k*cs;a=big['source']+relative; size=min(cs,big['size']-relative);b=a+size-1
 for attempt in range(6):
  try:
   u=urllib.request.Request(r['base'],headers={'Range':f'bytes={a}-{b}','Accept-Encoding':'identity'})
   with urllib.request.urlopen(u,timeout=60) as resp:
    assert resp.headers.get('Content-Range')==f"bytes {a}-{b}/{r['base_size']}"
    data=resp.read(size+1)
   assert len(data)==size; assert os.pwrite(fd,data,big['offset']+relative)==size;return
  except Exception:
   if attempt==5: raise
   time.sleep(attempt+1)
with concurrent.futures.ThreadPoolExecutor(12) as pool:
 for k,_ in enumerate(pool.map(block,range((big['size']+cs-1)//cs))):
  if k%60==0:print('live filesystem blocks',k,flush=True)
assert digest(big['offset'],big['size'],'sha512')==big['sha']
print('stock root verified SHA512',flush=True)
blocks=[]
for base in r['stock']:
 for relative in range(0,base['size'],cs):
  size=min(cs,base['size']-relative)
  blocks.append(dict(source=base['source']+relative,offset=base['offset']+relative,size=size,sha=digest(base['offset']+relative,size,'sha256'),name=base['name']))
r['stock']=blocks;r['sha256']=digest(0,r['size'],'sha256')
Path('recipe-final.json').write_text(json.dumps(r,ensure_ascii=False))
Path(r['name']+'.sha256').write_text(r['sha256']+'  '+r['name']+'\n')
print(r['sha256'],flush=True)
