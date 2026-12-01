"""Drive the public share-to-download flow on a disposable Android emulator."""
import re
import subprocess
import time
import xml.etree.ElementTree as ET
from pathlib import Path
import os

out=Path(os.environ['RUNNER_TEMP'])/'tube-qa'
out.mkdir(exist_ok=True)
def adb(*args, check=True):
    return subprocess.run(['adb',*args],capture_output=True,check=check,timeout=25).stdout
def screen():
    raw=adb('exec-out','uiautomator','dump','/dev/tty',check=False)
    try: return ET.fromstring(raw[raw.index(b'<?xml'):raw.rindex(b'</hierarchy>')+12])
    except (ValueError,ET.ParseError): return ET.Element('hierarchy')
def tap(labels):
    for attempt in range(8):
        for node in screen().iter('node'):
            names=[node.get(k,'') for k in ('text','content-desc')]
            if any(name.casefold() in labels for name in names):
                x,y,r,b=map(int,re.findall(r'\d+',node.get('bounds')))
                adb('shell','input','tap',str((x+r)//2),str((y+b)//2));return
        time.sleep(1)
    raise RuntimeError('Missing control '+repr(labels))

pkg='gmd.wintersnow.tube'
act=pkg+'/.TubeActivity'
adb('shell','am','start','-W','-n',act)
time.sleep(3)
(out/'home.png').write_bytes(adb('exec-out','screencap','-p'))
assert adb('shell','pidof',pkg).strip()
adb('shell','am','start','-n',act,'-a','android.intent.action.SEND','-t','text/plain','--es',
    'android.intent.extra.TEXT','https://youtu.be/jNQXAC9IVRw')
tap({'скачать аудио m4a'})
tap({'save','сохранить'})
result=''
for attempt in range(26):
    ui=screen()
    result=next((n.get('text','') for n in ui.iter('node') if n.get('text','').startswith(('Скачано ·','Не удалось скачать'))),'')
    if result: break
    time.sleep(2)
(out/'download-result.txt').write_text(result+'\n')
print('Live download:',result,flush=True)
(out/'download.png').write_bytes(adb('exec-out','screencap','-p'))
crash=adb('logcat','-b','crash','-d').decode(errors='replace')
(out/'crash.txt').write_text(crash)
if f'Process: {pkg},' in crash or not adb('shell','pidof',pkg).strip():
    print(crash);raise RuntimeError('Native app crashed')
if result.startswith('Скачано ·'):
    listing=adb('shell','find','/sdcard/Download','-iname','*.m4a').decode().splitlines()
    if not listing: raise RuntimeError('Missing M4A export')
    adb('pull',listing[-1].strip(),str(out/'sample.m4a'))
    # The audio export must have exactly one audio stream.
    import json
    tracks=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_entries','stream=codec_type','-of','json',out/'sample.m4a']))
    assert [t['codec_type'] for t in tracks['streams']] == ['audio']
    (out/'sample.m4a').unlink()
elif 'YouTube запросил вход' not in result and 'YouTube запросил проверку' not in result:
    raise RuntimeError(result or 'No terminal status for download')
