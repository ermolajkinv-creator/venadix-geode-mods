#!/usr/bin/env python3
"""Local chat API for Nyarch, with opt-in RU/EN translation and llama.cpp."""
import functools
import hmac
import html
import json
import os
from pathlib import Path
import re
import secrets
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

DATA = Path('/usr/local/share/winteros/media')
STATE = Path(os.environ.get('XDG_CONFIG_HOME', Path.home()/'.config'))/'winter-ai'
SETTINGS = STATE/'profile.json'
BASE_MODEL = DATA/'qwen2.5-0.5b-instruct-q4_k_m.gguf'
PORT = 18200 + 2 * (os.getuid() % 8000)
BACKEND = 'http://127.0.0.1:'+str(PORT + 1)
API = 'http://127.0.0.1:'+str(PORT)+'/v1'
APP = 'moe.nyarchlinux.assistant'

def load():
    if SETTINGS.exists():
        return json.loads(SETTINGS.read_text())
    return {'model':str(BASE_MODEL),'english':False,'gpu':True}

def token():
    STATE.mkdir(mode=0o700,parents=True,exist_ok=True)
    file=STATE/'key'
    try:
        candidate=STATE/('.key-'+secrets.token_hex(8))
        fd=os.open(candidate,os.O_CREAT|os.O_EXCL|os.O_WRONLY,0o600)
        with os.fdopen(fd,'w') as stream: stream.write(secrets.token_hex(32)+'\n')
        try: os.link(candidate,file)
        except FileExistsError: pass
    finally:
        candidate.unlink(missing_ok=True)
    return file.read_text().strip()

def request(url, data=None, headers=None, timeout=180):
    headers=dict(headers or {})
    body=None
    if data is not None:
        body=json.dumps(data).encode()
        headers['Content-Type']='application/json'
    with urllib.request.urlopen(urllib.request.Request(url,body,headers),timeout=timeout) as r:
        return json.load(r)

@functools.lru_cache(maxsize=256)
def translate(text,src,dst):
    if not text.strip(): return text
    # Keep code and inline literals byte-for-byte; never send them to the translator.
    parts=re.split(r'(```[\s\S]*?```|`[^`\n]*`)',text)
    out=[]
    for i,part in enumerate(parts):
        if i%2 or not part.strip(): out.append(part);continue
        for line in part.splitlines(keepends=True):
            for chunk in re.findall(r'.{1,600}(?:\s+|$)|.{1,600}',line,flags=re.S):
                core=chunk.strip()
                if not core: out.append(chunk);continue
                query=urllib.parse.urlencode(dict(client='gtx',sl=src,tl=dst,dt='t',q=core))
                rows=request('https://translate.googleapis.com/translate_a/single?'+query, timeout=20)[0]
                result=''.join(row[0] for row in rows if row and isinstance(row[0],str))
                if not result: raise ValueError('Google не вернул перевод')
                out.append(chunk[:len(chunk)-len(chunk.lstrip())]+html.unescape(result)+chunk[len(chunk.rstrip()):])
    return ''.join(out)

def chat(body,english,key):
    if not isinstance(body.get('messages'),list): raise ValueError('messages должен быть списком')
    if english:
        for msg in body['messages']:
            content=msg.get('content')
            if isinstance(content,str) and msg.get('role') in ('user','assistant'):
                msg['content']=translate(content,'ru','en')
            elif isinstance(content,list) and msg.get('role') in ('user','assistant'):
                for fragment in content:
                    if fragment.get('type')=='text': fragment['text']=translate(fragment['text'],'ru','en')
    body.update(model='winter-local',stream=False)
    body.pop('stream_options',None)
    result=request(BACKEND+'/v1/chat/completions',body,{'Authorization':'Bearer '+key})
    if english:
        for item in result['choices']:
            msg=item['message']
            if isinstance(msg.get('content'),str): msg['content']=translate(msg['content'],'en','ru')
    return result

class Handler(BaseHTTPRequestHandler):
    def log_message(self,*args): pass
    def reply(self,status,data,mime='application/json'):
        payload=json.dumps(data,ensure_ascii=False).encode() if mime=='application/json' else data
        self.send_response(status);self.send_header('Content-Type',mime)
        self.send_header('Content-Length',str(len(payload)));self.end_headers();self.wfile.write(payload)
    def authorized(self):
        if hmac.compare_digest(self.headers.get('Authorization',''),'Bearer '+self.server.key):return True
        self.reply(401,{'error':{'message':'Local API key required'}});return False
    def do_GET(self):
        if not self.authorized():return
        if self.path!='/v1/models':self.send_error(404);return
        self.reply(200,{'object':'list','data':[{'id':'winter-local','object':'model','owned_by':'local'}]})
    def do_POST(self):
        if not self.authorized():return
        if self.path!='/v1/chat/completions':self.send_error(404);return
        try:
            n=int(self.headers.get('Content-Length','0'))
            if not 0<n<=2_000_000: self.send_error(413);return
            body=json.loads(self.rfile.read(n));stream=body.get('stream',False)
            result=chat(body,load()['english'],self.server.key)
            if not stream: self.reply(200,result);return
            chunks=[]
            for item in result['choices']:
                for delta,reason in [(item['message'],None),({},item.get('finish_reason','stop'))]:
                    chunks.append('data: '+json.dumps({'id':result['id'],'object':'chat.completion.chunk',
                        'created':result.get('created',int(time.time())),'model':'winter-local',
                        'choices':[{'index':item.get('index',0),'delta':delta,'finish_reason':reason}]})+'\n\n')
            self.reply(200,(''.join(chunks)+'data: [DONE]\n\n').encode(),'text/event-stream')
        except (ValueError,TypeError,KeyError,IndexError) as e:
            self.reply(400,{'error':{'message':str(e)}})
        except (OSError,TimeoutError) as e:
            msg='Проверь доступ к Google Translate и состояние локальной модели.' if load()['english'] else 'Проверь состояние локальной модели.'
            self.reply(502,{'error':{'message':msg}})

def backend():
    c=load(); token()
    args=['llama-server','--model',c['model'],'--alias','winter-local','--host','127.0.0.1',
          '--port',str(PORT+1),'--ctx-size','4096','--api-key-file',str(STATE/'key')]
    if c['gpu']:
        child=subprocess.Popen(args+['--n-gpu-layers','auto'])
        healthy=False
        while child.poll() is None:
            try: request(BACKEND+'/health',headers={'Authorization':'Bearer '+(STATE/'key').read_text().strip()},timeout=2); healthy=True;break
            except OSError: time.sleep(1)
        if healthy: return child.wait()
    return subprocess.call(args+['--n-gpu-layers','0','--device','none'])

def dialog(*args):return subprocess.check_output(['kdialog',*args],text=True).strip()

def configure():
    c=load()
    choice=dialog('--menu','Профиль локальной модели','base','Комплектная Qwen (русский и английский)','custom','Выбрать файл GGUF')
    path=str(BASE_MODEL) if choice=='base' else dialog('--getopenfilename',str(Path.home()),'*.gguf')
    if not Path(path).is_file(): raise ValueError('Файл модели недоступен')
    english=choice=='custom' and dialog('--menu','Языки модели','multi','Многоязычная · общаться локально','en','Только английский · отправлять текст в Google для перевода')=='en'
    gpu=dialog('--menu','Вычисления','auto','Автоматически · Vulkan с возвратом на CPU','cpu','Только процессор')=='auto'
    token()
    tmp=SETTINGS.with_suffix('.tmp');tmp.write_text(json.dumps(dict(model=path,english=english,gpu=gpu)));tmp.replace(SETTINGS)
    subprocess.run(['systemctl','--user','try-restart','winter-model.service','winter-chat.service'],check=True)

def setup_nyarch():
    marker=STATE/'nyarch-v1'
    if marker.exists():return
    import ast
    cmd=['flatpak','run','--command=gsettings',APP]
    raw=subprocess.check_output(cmd+['get',APP,'llm-settings'],text=True).strip()
    settings=json.loads(ast.literal_eval(raw))
    settings['openai']={'endpoint':API,'api':token(),'model':'winter-local','custom_model':True,'streaming':False,'advanced_params':False}
    subprocess.run(cmd+['set',APP,'llm-settings',json.dumps(settings)],check=True)
    subprocess.run(cmd+['set',APP,'language-model','openai'],check=True)
    for setting in ('tts-on','websearch-on'):
        subprocess.run(cmd+['set',APP,setting,'false'],check=True)
    marker.touch()

if __name__=='__main__':
    mode=sys.argv[1]
    if mode=='backend':sys.exit(backend())
    elif mode=='api':
        server=ThreadingHTTPServer(('127.0.0.1',PORT),Handler);server.key=token();server.serve_forever()
    elif mode=='settings':
        try:configure()
        except subprocess.CalledProcessError:sys.exit(1)
    elif mode=='nyarch':setup_nyarch()
    elif mode=='ready':
        auth={'Authorization':'Bearer '+token()}
        for _ in range(120):
            try:
                request(BACKEND+'/health',headers=auth,timeout=2)
                request(API+'/models',headers=auth,timeout=2)
                break
            except OSError: time.sleep(1)
        else: sys.exit(1)
                                                                                          