#!/usr/bin/python3 -I
"""One-shot Solaar HID++ backend for Logitech Signature Plus M750 / M750 L."""
from contextlib import ExitStack
import fcntl
import json
import logging
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace

DPI = 0x2201
KEYS = 0x1B04
BATTERY = 0x1004
CID = {'back':0x53,'forward':0x56,'middle':0x52,'dpi':0xFD}
NAMES = {value:name for name,value in CID.items()}
MODEL = re.compile(r'(?:(?:Logi|Logitech) )?(?:Signature(?: Plus)? )?M750 ?L?(?: for Business)?',re.I)
OFFLINE = 'Мышь Logitech M750 не отвечает. Проверь подключение и подвигай мышью.'
ACCESS = 'Нет доступа к HID++. Проверь разрешения Solaar для мыши или приёмника Logi Bolt.'
ERROR = 'Не удалось прочитать данные M750. Проверь подключение и повтори попытку.'
RETRY = 'Не удалось подтвердить все изменения. Часть настроек могла примениться. Обнови данные мыши.'


def _result(state,message):
    return dict(state=state,message=message,dpi=None,choices=[],buttons={},mapped={},battery='')


def _library():
    # Imported only in the worker. Solaar loads its own GDK and rule modules.
    site = os.environ.get('WINTR_SOLAAR_SITE')
    if site and (Path(site)/'logitech_receiver').is_dir():
        sys.path.insert(0,site)
    from logitech_receiver import base, device, exceptions, hidpp10, hidpp20, receiver, settings_templates
    return SimpleNamespace(base=base,device=device,errors=exceptions,hidpp10=hidpp10,
                           hid=hidpp20.Hidpp20(),bolt=receiver.BoltReceiver,
                           resolutions=settings_templates.produce_dpi_list)


def _pid(value):
    return f'{value:04X}' if isinstance(value,int) else str(value).upper()


def _supported(info):
    if _pid(info.vendor_id) != '046D' or getattr(info,'centurion',False):
        return False
    if _pid(info.product_id) == 'C548':
        return info.bus_id == 3 and not info.isDevice and info.interface in (2,'02','2',None)
    return _pid(info.product_id) == 'B02C' and info.bus_id == 5 and bool(info.isDevice)


def _bolt_mice(api, info, stack):
    # Solaar's Receiver.__init__ writes DEVICES_CONFIGURATION on discovery.
    # Only use its read-only pairing-register methods, through one Bolt handle.
    handle = api.base.open_path(info.path)
    if handle is None:
        raise PermissionError
    stack.callback(api.base.close,handle)

    class Bolt:
        read_register = api.hidpp10.read_register
        device_codename = api.bolt.device_codename
        device_pairing_information = api.bolt.device_pairing_information

        def request(self,request_id,*params):
            return api.base.request(handle,0xFF,request_id,*params)

        def __contains__(self,slot):
            return slot in self._devices

    bolt = Bolt()
    bolt.path,bolt.handle,bolt._devices = info.path,handle,{}
    # Avoid opening unrelated child hidraw nodes. Route requests via the receiver.
    transport = SimpleNamespace(request=api.base.request,ping=api.base.ping,
                                find_paired_node=lambda *_:None,close=api.base.close)
    for slot in range(1,7):
        try:
            pairing = bolt.device_pairing_information(slot)
        except api.errors.NoSuchDevice:
            continue
        if str(pairing['kind']).lower() != 'mouse':
            continue
        if _pid(pairing['wpid']) != 'B02C' and not MODEL.fullmatch(bolt.device_codename(slot) or ''):
            continue
        dev = api.device.Device(transport,bolt,slot,True,pairing_info=pairing)
        bolt._devices[slot] = dev
        stack.callback(dev.close)
        yield dev


def _candidates(api,stack):
    seen = set()
    for info in api.base.receivers_and_devices():
        if not _supported(info) or info.path in seen:
            continue
        seen.add(info.path)
        if not os.access(info.path,os.R_OK|os.W_OK):
            raise PermissionError
        if info.isDevice:
            dev = api.device.create_device(api.base,info)
            if dev is None:
                raise OSError
            stack.callback(dev.close)
            yield dev
        else:
            yield from _bolt_mice(api,info,stack)


def _confirmed(api,dev):
    if not dev.ping() or dev.protocol < 2 or str(dev.kind).lower() != 'mouse':
        return False
    # The friendly name can be changed. Read the actual product name via 0x0005.
    return bool(MODEL.fullmatch(' '.join((api.hid.get_name(dev) or '').split())))


def _read_dpi(dev):
    data = dev.feature_request(DPI,0x20,0)
    if not data or data[0] != 0 or len(data)<3:
        return None
    return int.from_bytes(data[1:3],'big') or int.from_bytes(data[3:5],'big') or None


def _mapping(dev,cid):
    # mapped_to is cached by Solaar even before the device acknowledges a write.
    raw = dev.feature_request(KEYS,0x20,*struct.pack('!H',cid))
    if not raw or len(raw)<5:
        return None
    source,flags,target = struct.unpack('!HBH',raw[:5])
    if source != cid or flags & 0x55:  # diverted, persistent diversion, raw XY
        return None
    return NAMES.get(target or source)


def _battery(dev):
    raw = dev.feature_request(BATTERY,0x10)
    if not raw or len(raw)<2:
        return ''
    if 0 < raw[0] <= 100:
        return f'{raw[0]} %'
    return {1:'Критически низкий',2:'Низкий',4:'Хороший',8:'Полный'}.get(raw[1],'')


def _snapshot(api,dev):
    status = _result('ok','Logitech M750 подключена.')
    controls = {}
    if BATTERY in dev.features:
        try:
            status['battery'] = _battery(dev)
        except api.errors.FeatureCallError:
            pass
    if DPI in dev.features:
        try:
            values = api.resolutions(DPI,0x10,1,dev,0)
            choices = sorted({int(v) for v in values if 400<=v<=4000})
            current = _read_dpi(dev)
            if current in choices:
                status.update(dpi=current,choices=choices)
        except (api.errors.FeatureCallError,AssertionError,ValueError):
            pass
    if KEYS in dev.features:
        for key in dev.keys or ():
            if key is None or int(key.key) not in NAMES or not (key.flags.value & 0x10):
                continue
            cid = int(key.key)
            try:
                allowed = {int(v) for v in key.remappable_to}
                options = [name for name,value in CID.items() if value in allowed]
                mapped = _mapping(dev,cid)
            except api.errors.FeatureCallError:
                continue
            if len(options)<2 or mapped not in options:
                continue
            name = NAMES[cid]
            status['buttons'][name] = options
            status['mapped'][name] = mapped
            controls[name] = key
    if not status['choices']:
        status['message'] = 'Logitech M750 подключена. Данные DPI недоступны.'
    return status,controls


def _valid(dpi,buttons):
    return (type(dpi) is int and 400<=dpi<=4000 and type(buttons) is dict and
            all(type(k) is str and type(v) is str and k in CID and v in CID
                for k,v in buttons.items()))


def _operate(api,request):
    with ExitStack() as stack:
        mice = [dev for dev in _candidates(api,stack) if _confirmed(api,dev)]
        if not mice:
            return _result('offline',OFFLINE)
        if len(mice)>1:
            return _result('error','Подключено несколько M750. Оставь подключённой одну мышь.')
        dev = mice[0]
        status,keys = _snapshot(api,dev)
        if request == {'action':'probe'}:
            return status
        dpi,buttons = request.get('dpi'),request.get('buttons')
        if (request.get('action')!='apply' or not _valid(dpi,buttons) or dpi not in status['choices']
                or any(target not in status['buttons'].get(key,[]) for key,target in buttons.items())):
            return _result('error','Мышь не поддерживает выбранные DPI или назначение кнопок.')
        if not _confirmed(api,dev):
            return _result('offline',OFFLINE)
        if dpi != status['dpi']:
            dev.feature_request(DPI,0x30,*struct.pack('!BH',0,dpi))
            if _read_dpi(dev) != dpi:
                return _result('error',RETRY)
            status['dpi'] = dpi
        for key,target in buttons.items():
            if target != status['mapped'][key]:
                keys[key].remap(CID[target])
                if _mapping(dev,CID[key]) != target:
                    return _result('error',RETRY)
                status['mapped'][key] = target
        status['message'] = 'Настройки M750 подтверждены мышью.'
        return status


def _worker(request):
    logging.disable(logging.CRITICAL)
    try:
        api = _library()
    except (ImportError,AttributeError,ValueError):
        return _result('missing','Не удалось загрузить библиотеку Solaar и её зависимости.')
    try:
        return _operate(api,request)
    except PermissionError:
        return _result('access',ACCESS)
    except (api.errors.NoReceiver,api.errors.NoSuchDevice,api.errors.DeviceUnreachable,FileNotFoundError):
        return _result('offline',OFFLINE)
    except Exception:
        return _result('error',RETRY if request.get('action')=='apply' else ERROR)


def _run(request):
    data = Path(os.environ.get('XDG_DATA_HOME') or Path.home()/'.local/share')
    version = f'python{sys.version_info.major}.{sys.version_info.minor}'
    site = data/'wintr-logitech/usr/lib'/version/'site-packages'
    if not (site/'logitech_receiver').is_dir():
        site = Path('/usr/local/lib/wintr-logitech/usr/lib')/version/'site-packages'
    script = Path(__file__).resolve()
    try:
        with script.open('rb') as guard,tempfile.TemporaryDirectory(prefix='wintr-mouse-') as home:
            fcntl.flock(guard,fcntl.LOCK_EX|fcntl.LOCK_NB)
            env = dict(PATH='/usr/bin',LANG='C.UTF-8',HOME=home,XDG_CONFIG_HOME=home,
                       XDG_CACHE_HOME=home,WINTR_SOLAAR_SITE=str(site))
            proc = subprocess.run(['/usr/bin/python3','-IB',str(script),'--worker'],
                                  input=json.dumps(request),stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,
                                  text=True,encoding='utf-8',timeout=18,env=env,cwd=home,check=True)
            result = json.loads(proc.stdout)
            if isinstance(result,dict) and result.get('state') in ('ok','access','missing','offline','error'):
                return result
    except BlockingIOError:
        return _result('error','Идёт другое обращение к мыши. Повтори попытку.')
    except subprocess.TimeoutExpired:
        return _result('error',RETRY if request['action']=='apply' else 'Мышь не успела ответить. Обнови данные.')
    except (OSError,ValueError,subprocess.SubprocessError):
        pass
    return _result('error',RETRY if request['action']=='apply' else ERROR)


def probe() -> dict:
    return _run({'action':'probe'})


def apply(dpi:int, buttons:dict[str,str]|None=None) -> dict:
    if buttons is None:
        buttons = {}
    if not _valid(dpi,buttons):
        return _result('error','Проверь значение DPI и назначение кнопок.')
    return _run(dict(action='apply',dpi=dpi,buttons=dict(buttons)))


if __name__ == '__main__' and sys.argv[1:]==['--worker']:
    print(json.dumps(_worker(json.load(sys.stdin))))
