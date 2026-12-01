"""Drive the stock Android file picker and verify the exported dash orb bytes."""
import json,re,subprocess,sys,time,xml.etree.ElementTree as ET
from pathlib import Path

def adb(*args):return subprocess.check_output(['adb',*args],encoding='utf-8').strip()
def sh(*args):return adb('shell',*args)
def nodes():
    for attempt in range(6):
        path='/sdcard/window-'+str(time.monotonic_ns())+'.xml'
        sh('uiautomator','dump',path)
        xml=sh('sh','-c',f"'cat {path} 2>/dev/null || true'")
        if xml.startswith('<?xml'):
            return list(ET.fromstring(xml).iter('node'))
        time.sleep(.25)
    raise AssertionError('No fresh accessibility tree')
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
tap('Моды Geode');find('Winter Dash Orb')
Path('winterinstaller-dark.png').write_bytes(subprocess.check_output(['adb','exec-out','screencap','-p']))
tap('Winter Dash Orb');tap('Сохранить из комплекта')
def belongs_to_picker(ns):
    return any(n.get('package','').endswith('documentsui') for n in ns)

def choose_destination():
    for _ in range(14):
        ns=nodes()
        if not belongs_to_picker(ns):time.sleep(.4);continue
        labels=[n.get('text','').lower() for n in ns]
        ready=next((n for n in ns if n.get('text','').lower()=='use this folder' and n.get('enabled')=='true'),None)
        # When already inside WinterQA the breadcrumb is in the toolbar.
        if ready is not None and 'winterqa' in labels and 'download' not in labels and not any(n.get('resource-id','').endswith('/title') and n.get('text')=='WinterQA' for n in ns):
            tap('Use this folder');tap('Allow');return
        if any(n.get('text')=='WinterQA' and ('/title' in n.get('resource-id','') or n.get('class')=='android.widget.TextView') for n in ns) and ready is None:
            tap('WinterQA');continue
        if 'download' in labels and 'winterqa' not in labels:
            tap('Download');continue
        if ready is not None and 'winterqa' in labels:
            tap('Use this folder');tap('Allow');return
        if 'winterqa' in labels:tap('WinterQA');continue
        if 'downloads' in labels:tap('Downloads');continue
        if 'winterqa' not in labels and ready is None:
            time.sleep(.4)
    raise AssertionError('Cannot select WinterQA: '+str(labels))
choose_destination()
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

# Exercise the exact network download and re-import path with a small public game.
tap('Поиск по названию');sh('input','text','Phone');sh('input','keyevent','4')
tap('Phone Case Simulator');tap('Скачать файл')
choose_destination()
classic=next(i for i in catalog if i['key']=='Phone Case Simulator')
classic_path='/sdcard/Download/WinterQA/'+classic['file']
for _ in range(90):
    if classic['sha'] in sh('sh','-c',f"'sha256sum {classic_path} 2>/dev/null || true'"):break
    time.sleep(.5)
else:raise AssertionError('Network download failed: '+str([n.get('text') for n in nodes()]))
tap('Настройки');tap('Добавить APK с телефона')
for _ in range(12):
    ns=nodes()
    if not belongs_to_picker(ns):time.sleep(.3);continue
    values=[n.get('text','').lower() for n in ns]
    if classic['file'].lower() in values:break
    if 'winterqa' in values:tap('WinterQA')
    elif 'download' in values:tap('Download')
    elif 'downloads' in values:tap('Downloads')
    else:
        drawer=next((n.get('content-desc') for n in ns if n.get('content-desc') in ('Show roots','Open navigation drawer')),None)
        if drawer:tap(drawer)
        else:time.sleep(.3)
tap(classic['file']);find('Название приложения');sh('input','text','YulikTest');tap('Добавить')
find('Добавлено: YulikTest')
print('GitHub public download and local APK import passed.')
