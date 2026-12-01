"""Start the fork's actual settings, pick a palette, and store the native region."""
from pathlib import Path
import os, re, subprocess, time, xml.etree.ElementTree as ET
out=Path(os.environ['RUNNER_TEMP'])/'winter-settings'
out.mkdir(exist_ok=True)
def adb(*args,check=True):
    return subprocess.run(['adb',*args],capture_output=True,check=check,timeout=40).stdout
pkg='com.wintersnowgd.wintert'
def state():
    data=adb('exec-out','uiautomator','dump','/dev/tty',check=False)
    try: return ET.fromstring(data[data.index(b'<?xml'):data.rindex(b'</hierarchy>')+12])
    except (ValueError,ET.ParseError): return ET.Element('hierarchy')
def find(label):
    for attempt in range(10):
        root=state()
        nodes=list(root.iter('node'))
        if any(n.get('text') in ('Help fix crashes?', 'Помочь исправлять вылеты?') for n in nodes):
            decline=next((n for n in nodes if n.get('text') in ('No', 'Нет')),None)
            if decline is not None:
                x,y,r,b=map(int,re.findall(r'\d+',decline.get('bounds')))
                adb('shell','input','tap',str((x+r)//2),str((y+b)//2))
                time.sleep(1)
                continue
        for node in root.iter('node'):
            if label in (node.get('text'),node.get('content-desc')):
                return node
        scroll=next((n for n in root.iter('node') if n.get('scrollable')=='true'),None)
        if scroll is not None:
            x,y,r,b=map(int,re.findall(r'\d+',scroll.get('bounds')))
            adb('shell','input','swipe',str((x+r)//2),str(y+(b-y)*8//10),str((x+r)//2),str(y+(b-y)*3//10),'420')
        time.sleep(0.7)
    raise RuntimeError('Missing control '+label)
def tap(label):
    x,y,r,b=map(int,re.findall(r'\d+',find(label).get('bounds')))
    adb('shell','input','tap',str((x+r)//2),str((y+b)//2));time.sleep(1)
adb('logcat','-c')
try:
    output=adb('shell','am','start','-W','-n',pkg+'/cat.narezany.margyt.SettingsActivity')
    print(output.decode(),flush=True)
    time.sleep(4)
    tap('Профили просмотра')
    tap('Дома')
    tap('Сохранить текущие настройки')
    tap('Профили просмотра')
    tap('Дома')
    tap('Применить профиль')
    find('Запомнить текущий регион')
    tap('Запомнить текущий регион')
    find('Включить любимый регион')
    tap('Включить любимый регион')
    find('Пауза DEX-плагинов')
    (out/'controls.png').write_bytes(adb('exec-out','screencap','-p'))
    print('Region controls and DEX pause switch rendered; favourite region was saved and selected.',flush=True)
finally:
    (out/'last.xml').write_bytes(ET.tostring(state(),encoding='utf-8'))
    crash=adb('logcat','-b','crash','-d').decode(errors='replace')
    (out/'crash.txt').write_text(crash)
    if f'Process: {pkg},' in crash:
        print(crash);raise RuntimeError('The settings activity crashed')
