"""Drive the stock Android file picker and verify the exported dash orb bytes."""
import json,re,subprocess,sys,time,xml.etree.ElementTree as ET
from pathlib import Path

def adb(*args):return subprocess.check_output(['adb',*args],encoding='utf-8').strip()
def sh(*args):return adb('shell',*args)
def nodes():
    sh('uiautomator','dump','/sdcard/window.xml')
    return list(ET.fromstring(sh('cat','/sdcard/window.xml')).iter('node'))
def find(*choices):
    for _ in range(6):
        try:
            ns=nodes()
        except (ET.ParseError,subprocess.CalledProcessError):
            time.sleep(.5);continue
        for n in ns:
            if any(v.lower() in {n.get('text','').lower(),n.get('content-desc','').lower()} for v in choices):
                return n
        time.sleep(.4)
    raise AssertionError((choices,[(n.get('text'),n.get('content-desc')) for n in ns]))
def tap(*choices):
    n=find(*choices);x,y,X,Y=map(int,re.findall(r'\d+',n.get('bounds')))
    sh('input','tap',str((x+X)//2),str((y+Y)//2))
pkg='gmd.wintersnow.installer'
sh('input','keyevent','KEYCODE_WAKEUP');sh('wm','dismiss-keyguard')
sh('mkdir','-p','/sdcard/Download/WinterQA')
sh('am','start','-W','-n',pkg+'/.LibraryActivity')
find('Приложения');tap('Настройки');tap('Тема · Как в системе');tap('Тёмная')
tap('Моды Geode');tap('Winter Dash Orb');tap('Сохранить из комплекта')
# On a fresh API 35 AVD DocumentsUI starts at storage root or Recent.
ns=nodes()
def shows(ns,text):return any(n.get('text','').lower()==text.lower() for n in ns)
if not shows(ns,'Download') and not shows(ns,'Downloads') and not shows(ns,'WinterQA'):
    tap('Show roots','Open navigation drawer');tap('Downloads')
else:
    if not shows(ns,'WinterQA'):
        tap('Download','Downloads')
tap('WinterQA');tap('Use this folder');tap('Allow')
target='/sdcard/Download/WinterQA/venadix.winter-dash-orb.geode'
catalog=json.loads(Path('winter-installer/app/src/main/assets/catalog.json').read_text())
digest=next(i['sha'] for i in catalog if i['file']==target.split('/')[-1])
for _ in range(30):
    if digest in sh('sh','-c',f"'sha256sum {target} 2>/dev/null || true'"):break
    time.sleep(.5)
else:raise AssertionError('Exported orb missing or damaged: '+str([n.get('text') for n in nodes()]))
tap('Приложения');find('Настройки')
assert not sh('pidof',pkg)=='' 
print('Theme selection, catalog tabs, SAF folder grant and SHA-256 verified.')
