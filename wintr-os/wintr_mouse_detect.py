"""Read-only Signature Plus M750 detection for Wintr. No pairing or device writes."""
from dataclasses import dataclass
from pathlib import Path
import re
import time


MODEL = 'Logitech Signature Plus M750'
BT = 'Bluetooth'
BOLT = 'Logi Bolt'
LEVELS = {3:'Низкий',4:'Критический',6:'Средний',7:'Высокий',8:'Полный'}
SYS_LEVELS = {'low':3, 'critical':4, 'normal':6, 'high':7, 'full':8}
BLUEZ = 'org.bluez'
UPOWER = 'org.freedesktop.UPower'
NAME = re.compile(r'(?:(?:logitech|logi)\s+)?(?:signature(?:\s+plus)?\s+)?'
                  r'm\s?750(?:\s?(l|large))?(?:\s+for business)?(?:\s+mouse)?',re.I|re.ASCII)


@dataclass(frozen=True)
class MouseStatus:
    model: str = ''
    connected: bool = False
    paired: bool = False
    bolt: bool = False
    connection: str = ''
    percent: int | None = None
    level: str = ''

    @property
    def battery(self):
        if self.percent is not None:
            return f'{self.percent} %'
        return self.level or 'Нет данных'


def _model(name, vendor='', product=''):
    # 046d:b02c is shared by the two sizes. 046d:c548 denotes only the receiver.
    if vendor and not re.fullmatch(r'(?:0*46d|logi(?:tech)?(?:,?\s+inc\.?)?)',vendor.strip(),re.I):
        return ''
    match = NAME.fullmatch(' '.join(name.split()))
    if match:
        return MODEL + (' L' if match[1] else '')
    if vendor.lower().lstrip('0')=='46d' and product.lower().lstrip('0')=='b02c':
        return MODEL
    return ''


def _percent(value):
    if type(value) in (float,int) and 0 <= value <= 100:
        return round(value)
    return None


def _read(path):
    try:
        with path.open('r',encoding='utf-8',errors='replace') as stream:
            return stream.read(1024).strip()
    except OSError:
        return ''


def _bus(bus, bolt):
    return {'0005':BT, '0003':BOLT if bolt else 'USB'}.get(bus,'')


def _sysfs(root):
    usb = root/'bus/usb/devices'
    bolt = any(_read(p).lower()=='046d' and _read(p.parent/'idProduct').lower()=='c548'
               for p in usb.glob('*/idVendor'))
    inputs = set()
    for dev in (root/'class/input').glob('input[0-9]*'):
        vendor = _read(dev/'id/vendor').lower()
        if vendor and vendor != '046d':
            continue
        model = _model(_read(dev/'name'),vendor,_read(dev/'id/product'))
        if model:
            inputs.add((model,_bus(_read(dev/'id/bustype'),bolt)))

    for dev in (root/'bus/hid/devices').glob('*'):
        parts = dev.name.split(':')
        if len(parts)!=3 or parts[1].lower()!='046d':
            continue
        name = next((line[9:] for line in _read(dev/'uevent').splitlines() if line.startswith('HID_NAME=')), '')
        model = _model(name,parts[1],parts[2].split('.')[0])
        if model:
            inputs.add((model,_bus(parts[0],bolt)))

    batteries = []
    for dev in (root/'class/power_supply').glob('*'):
        if _read(dev/'scope').lower()=='system':
            continue
        model = _model(_read(dev/'model_name'),_read(dev/'manufacturer'))
        if not model:
            continue
        # Some kernel input nodes survive while a paired receiver mouse is asleep.
        online = _read(dev/'online') or _read(dev/'present')
        percent = _read(dev/'capacity')
        percent = _percent(int(percent)) if re.fullmatch('[0-9]{1,3}',percent) else None
        level = LEVELS.get(SYS_LEVELS.get(_read(dev/'capacity_level').lower()),'')
        transport = ''
        try:
            chain = dev.resolve().parts
        except (OSError,RuntimeError):
            chain = ()
        for node in reversed(chain):
            if re.match(r'^000[35]:046d:',node,re.I):
                transport = _bus(node[:4],bolt)
                break
        batteries.append((model,transport,online,percent,level))
    # HID may supply only B02C while the input child supplies the actual L size.
    # Don't turn that less specific record into a second, apparently awake mouse.
    inputs = {(m,b) for m,b in inputs if m!=MODEL or (MODEL+' L',b) not in inputs}
    return bolt,inputs,batteries


def _bluez(query):
    tree = query(BLUEZ,'/','org.freedesktop.DBus.ObjectManager','GetManagedObjects') or {}
    for services in tree.values():
        d = services.get('org.bluez.Device1')
        if not d or not (d.get('Connected') or d.get('Paired')):
            continue
        ids = re.match(r'^usb:v([0-9a-f]{4})p([0-9a-f]{4})',d.get('Modalias',''),re.I)
        vendor, product = ids.groups() if ids else ('','')
        model = _model(d.get('Name') or d.get('Alias',''),vendor,product)
        if model:
            level = services.get('org.bluez.Battery1',{}).get('Percentage')
            yield MouseStatus(model,bool(d.get('Connected')),bool(d.get('Paired')),
                              connection=BT,percent=_percent(level) if d.get('Connected') else None)


def _upower(query):
    paths = query(UPOWER,'/org/freedesktop/UPower',UPOWER,'EnumerateDevices') or []
    for path in paths:
        name = path.rsplit('/',1)[-1].lower()
        if not name.startswith(('mouse','unknown','battery_hid','gaming_input','bluetooth')):
            continue
        d = query(UPOWER,path,'org.freedesktop.DBus.Properties','GetAll',UPOWER+'.Device')
        if not d or d.get('Type') not in (0,2,5) or not d.get('IsPresent') or d.get('PowerSupply'):
            continue
        model = _model(d.get('Model',''),d.get('Vendor',''))
        if not model:
            continue
        # UPower synthesizes a legacy percentage for coarse levels. Only 1 (None)
        # explicitly indicates that Percentage is the device's usable reading.
        level = d.get('BatteryLevel')
        percent = _percent(d.get('Percentage')) if level==1 else None
        transport = BT if d.get('NativePath','').startswith('/org/bluez/') else ''
        yield model,transport,percent,LEVELS.get(level,'')


def _query():
    """Only call already-running services. Keep a shared time budget across requests."""
    try:
        from gi.repository import Gio, GLib
    except ImportError:
        return lambda *_:None
    try:
        bus = Gio.bus_get_sync(Gio.BusType.SYSTEM,None)
    except GLib.Error:
        return lambda *_:None
    deadline = time.monotonic()+1.2

    def query(service,path,interface,method,argument=None):
        remaining = int((deadline-time.monotonic())*1000)
        if remaining <= 0:
            return None
        args = GLib.Variant('(s)',(argument,)) if argument else None
        try:
            response = bus.call_sync(service,path,interface,method,args,None,Gio.DBusCallFlags.NO_AUTO_START,
                                     min(450,remaining),None)
            return response.unpack()[0]
        except GLib.Error:
            return None
    return query


def _detect(root,query):
    bolt,inputs,power = _sysfs(root)
    bluetooth = sorted(_bluez(query),key=lambda d:(d.connected,d.model,d.percent is not None),reverse=True)
    bt = bluetooth[0] if bluetooth else MouseStatus()
    model, transport = '', ''
    if bt.connected:
        model,transport = bt.model,BT
        if bt.percent is not None:
            return MouseStatus(model,True,bt.paired,bolt,BT,bt.percent)
    else:
        for name,bus in sorted(inputs,reverse=True):
            if bus==BT and any(not d.connected and d.model==name for d in bluetooth):
                continue
            if any(state=='0' and m==name and route in ('',bus) for m,route,state,_,_ in power):
                continue
            model,transport = name,bus
            break
    for name,bus,state,percent,level in sorted(power,key=lambda p:p[0],reverse=True):
        if state=='0' or (model and model!=name) or (bus and transport and bus!=transport):
            continue
        if not model and (state!='1' or (bt.paired and bus in ('',BT))):
            continue
        model,transport = name,transport or bus
        if percent is not None or level:
            return MouseStatus(name,True,bt.paired and name==bt.model,bolt,transport,
                               percent,level if percent is None else '')
    for name,bus,percent,level in _upower(query):
        if (model and name!=model) or (bus and transport and bus!=transport):
            continue
        if not model and (bt.paired or any(n==name and state=='0' for n,_,state,_,_ in power)):
            continue
        return MouseStatus(name,True,bt.paired and name==bt.model,bolt,transport or bus,percent,level)
    if model:
        return MouseStatus(model,True,bt.paired and model==bt.model,bolt,transport)
    if bt.paired:
        return MouseStatus(bt.model,False,True,bolt,BT)
    return MouseStatus(bolt=bolt)


def detect() -> MouseStatus:
    """Get one snapshot. Returned strings never include addresses, aliases or raw paths."""
    return _detect(Path('/sys'),_query())
