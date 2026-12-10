import os,hashlib,urllib.request as u,urllib.parse as up,json,base64,time,concurrent.futures as f
from pathlib import Path
def download(path,urls,size,sha):
 if path.exists() and path.stat().st_size==size:
  with path.open('rb') as z:
   if hashlib.file_digest(z,'sha256').hexdigest()==sha:return
 tmp=path.with_suffix(path.suffix+'.part')
 for i in range(5):
  try:
   with u.urlopen(u.Request(urls[i%len(urls)],headers={'Accept':'application/octet-stream'}),timeout=55) as r,tmp.open('wb') as o:
    h=hashlib.sha256()
    while b:=r.read(1024**2):o.write(b);h.update(b)
   if tmp.stat().st_size!=size or h.hexdigest()!=sha:raise ValueError('checksum '+path.name)
   tmp.rename(path);return
  except Exception as e:
   if i==4:raise
   time.sleep(.8+i)
def pull(a):
 path=Path('pkgs')/a['file'];alt='https://archive.archlinux.org/packages/'+a['n'][0]+'/'+a['n']+'/'+a['file']
 download(path,[a['url'],alt],a['size'],a['sha'])
 sign=base64.b64decode(a['sig']) if a['sig'] else u.urlopen(a['url']+'.sig',timeout=30).read()
 assert sign
 Path(str(path)+'.sig').write_bytes(sign)
def main():
 with f.ThreadPoolExecutor(12) as ex:list(ex.map(pull,json.load(open('packages-lock.json'))))
if __name__=='__main__':main()
