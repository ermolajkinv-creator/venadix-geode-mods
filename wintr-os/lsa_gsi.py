"""Run an x86_64 system partition in a temporary Android 13 AVD."""
import os
from pathlib import Path
import hashlib
import re
import shutil
import subprocess
import time

import lsa_formats as formats

ANDROID = Path('system-images/android-33/default/x86_64')
SDK = Path.home()/'.local/share/wintr-android-sdk'
WAYDROID = Path('/usr/share/waydroid-extra/images/system.img')
BWRAP = '/usr/bin/bwrap'
NAME = 'Wintr_LSA'
GIB = 1024**3


def sdk():
    for path in (SDK, Path.home()/'Android/Sdk', Path('/opt/android-sdk')):
        if (os.access(path/'emulator/emulator',os.X_OK) and
                all((path/ANDROID/f).is_file() for f in ('kernel-ranchu','system.img','ramdisk.img','vendor.img'))):
            return path
    return None


def example():
    root = sdk()
    if root:
        sample = root/'lsa/system.img'
        if sample.is_file() and not sample.is_symlink():
            return sample
        return root/ANDROID/'system.img'
    return WAYDROID if WAYDROID.is_file() else None


def compatibility(image, plan):
    root = sdk()
    if root and image.path==root/ANDROID/'system.img':
        return plan('avd','Диск Android SDK. Откроется отдельный Android 13 x86_64 без сети. Данные сеанса временные.')
    if image.path==WAYDROID and WAYDROID.is_file() and not WAYDROID.is_symlink():
        return plan('waydroid','Это установленная система Waydroid. Кнопка откроет твой обычный Android с его приложениями и данными.')
    if image.arch.startswith('arm'):
        return plan('','Для ARM нужен другой виртуальный процессор и комплект Android. Выбери GSI x86_64.')
    if image.arch!='x86_64':
        return plan('','Для запуска нужна подтверждённая архитектура x86_64. Проверь build.prop внутри system.img.')
    if 'waydroid' in image.label.lower():
        return plan('','Эта сборка рассчитана на Waydroid. Для отдельного запуска выбери GSI x86_64 или загрузочный диск.')
    if image.fs!='ext4':
        return plan('','Этот профиль принимает Android system.img в ext4.')
    if image.size > MAX_SYSTEM or image.size%4096:
        return plan('','Для этого профиля нужен размер до 3500 МиБ, кратный 4096 байтам.')
    if not root:
        return plan('','Нужны Android Emulator и Android 13 x86_64 (AOSP) в ~/Android/Sdk. Обычные диски можно запускать через QEMU.')
    if not os.access('/dev/kvm',os.R_OK|os.W_OK) or not os.access(BWRAP,os.X_OK):
        return plan('','Для запуска GSI требуются KVM и bubblewrap.')
    if not all(os.access('/usr/bin/'+tool,os.X_OK) for tool in ('lpmake','lpdump','adb')):
        return plan('','Установи android-tools с lpmake, lpdump и adb.')
    return plan('gsi','Android 13 · x86_64 · Без сети. Данные сеанса временные. Нужна совместимость с ядром, vendor и проверкой загрузки Android 13.')


def avd(folder,ram,cpus):
    home = folder/'home'
    data = home/'.android/avd'
    device = data/(NAME+'.avd')
    device.mkdir(parents=True,mode=0o700)
    (data/(NAME+'.ini')).write_text(
        f'avd.ini.encoding=UTF-8\npath=/work/home/.android/avd/{NAME}.avd\npath.rel=avd/{NAME}.avd\ntarget=android-33\n')
    (device/'config.ini').write_text(f"""AvdId={NAME}
avd.ini.displayname=Wintr LSA
avd.ini.encoding=UTF-8
image.sysdir.1={ANDROID}/
tag.id=default
tag.display=Default
abi.type=x86_64
hw.cpu.arch=x86_64
hw.cpu.ncore={cpus}
hw.ramSize={ram}
hw.keyboard=yes
hw.audioInput=no
hw.audioOutput=no
hw.gps=no
hw.camera.back=none
hw.camera.front=none
hw.lcd.height=1280
hw.lcd.width=720
hw.lcd.density=320
hw.gpu.enabled=yes
hw.gpu.mode=swiftshader
disk.dataPartition.size=3G
showDeviceFrame=no
fastboot.forceColdBoot=yes
PlayStore.enabled=false
""")
    # Keep Android tools in a separate home and network namespace, including adb.
    (home/'.android/advancedFeatures.ini').write_text('Vulkan = off\n')
    (home/'.android/emu-update-last-check.ini').touch()


def command(root,folder,ram,cpus,headless):
    env = dict(PATH='/usr/bin:/sdk/platform-tools',HOME='/work/home',LANG='C.UTF-8',USER='wintr',
               ANDROID_HOME='/sdk',ANDROID_SDK_ROOT='/sdk',ANDROID_AVD_HOME='/work/home/.android/avd',
               ANDROID_EMULATOR_HOME='/work/home/.android',XDG_RUNTIME_DIR='/run/user',
               QT_QPA_PLATFORM='offscreen' if headless else 'xcb',TMPDIR='/tmp',
               ANDROID_EMULATOR_USE_SYSTEM_LIBS='1')
    args = [BWRAP,'--die-with-parent','--unshare-all','--new-session',
            '--ro-bind','/usr/bin','/usr/bin','--ro-bind','/usr/lib','/usr/lib',
            '--ro-bind','/usr/share','/usr/share','--symlink','usr/bin','bin','--symlink','usr/lib','lib',
            '--symlink','usr/lib','lib64','--symlink','lib','/usr/lib64',
            '--dev','/dev','--dev-bind','/dev/kvm','/dev/kvm','--proc','/proc',
            '--tmpfs','/dev/shm','--tmpfs','/tmp','--dir','/run','--perms','0700','--dir','/run/user',
            '--ro-bind','/sys/devices/system/cpu','/sys/devices/system/cpu',
            '--ro-bind','/etc/fonts','/etc/fonts','--ro-bind','/etc/localtime','/etc/localtime',
            '--ro-bind',str(root),'/sdk','--bind',str(folder),'/work','--chdir','/work']
    if not headless:
        display = os.environ.get('DISPLAY','')
        match = re.fullmatch(r':(\d{1,4})(?:\.\d+)?',display)
        if not match:
            raise RuntimeError('Для окна Android требуется локальный X11 или XWayland.')
        sock = '/tmp/.X11-unix/X'+match.group(1)
        args += ['--ro-bind',sock,sock]
        env['DISPLAY']=display
        auth = Path(os.environ.get('XAUTHORITY') or Path.home()/'.Xauthority')
        if auth.is_file():
            args += ['--ro-bind',str(auth),'/run/session.auth']
            env['XAUTHORITY']='/run/session.auth'
    emulator = ['/sdk/emulator/emulator','-avd',NAME,'-sysdir',f'/sdk/{ANDROID}','-system',f'/sdk/{ANDROID}/system.img',
                '-memory',str(ram),'-cores',str(cpus),'-gpu','swiftshader','-no-snapshot',
                '-no-audio','-no-boot-anim','-no-metrics','-no-window' if headless else '-no-skin']
    return args,emulator,env


# Exact layout of the Android SDK's AOSP Android 13 x86_64 revision 2 disk.
# Offsets in SOURCE are sectors relative to the super partition, not the disk.
BASE_SHA = '9e5e07ecc221040fc4dce7db05087338e74882aabf65bf9a95150dbce0cae55e'
SUPER_START, SUPER_SIZE, DISK_SIZE = 2097152, 4303355904, 4306501632
SOURCE = dict(system_ext=(1708032,285800), product=(1994752,621528), vendor=(2617344,190480))
ALIGN = 1024**2
MAX_SYSTEM = 3500*ALIGN


def check(stop):
    if stop.is_set():
        raise formats.Cancelled('Подготовка отменена.')


def transfer(src,dst,start,offset,length,stop):
    while length:
        check(stop)
        n = min(length,8*ALIGN)
        try:
            sent = os.copy_file_range(src,dst,n,start,offset)
        except OSError:
            buf = os.pread(src,n,start)
            sent = os.pwrite(dst,buf,offset)
        if sent<=0:
            raise OSError('Не удалось перенести раздел. Проверь файл и свободное место.')
        length -= sent
        start += sent
        offset += sent


def valid_base(src,stop):
    if os.fstat(src.fileno()).st_size!=DISK_SIZE:
        return False
    sha=hashlib.sha256()
    while part:=src.read(4*ALIGN):
        check(stop)
        sha.update(part)
    return sha.hexdigest()==BASE_SHA


def layout(folder,size):
    if not 0<size<=MAX_SYSTEM or size%4096:
        raise ValueError('Нужен образ ext4 размером до 3500 МиБ, кратным 4096 байтам.')
    sizes = {k:v[1]*512 for k,v in SOURCE.items()}
    sizes['system'] = size
    lp = folder/'partitions.img'
    group = 'emulator_dynamic_partitions'
    make = ['/usr/bin/lpmake','-d',str(SUPER_SIZE),'-m','65536','-s','2','-g',group+':4294967296']
    for key,n in sizes.items():
        make += ['-p',f'{key}:readonly:{n}:{group}']
    result = subprocess.run([*make,'-F','-o',str(lp)],capture_output=True,timeout=25)
    if result.returncode or lp.stat().st_size!=SUPER_SIZE:
        raise RuntimeError('Не удалось создать временную таблицу разделов Android.')
    table = subprocess.check_output(['/usr/bin/lpdump',str(lp)],stderr=subprocess.DEVNULL,
                                    text=True,timeout=10,env={'LC_ALL':'C'})
    offsets = {}
    last = ALIGN
    for start,end,name,sectors in re.findall(r'^super: (\d+) \.\. (\d+): (\w+) \((\d+) sectors\)',table,re.M):
        lo,hi = int(start)*512,int(end)*512
        if not (last<=lo<hi<=SUPER_SIZE and hi-lo==sizes.get(name)==int(sectors)*512 and name not in offsets):
            raise ValueError('Неожиданная разметка виртуального диска.')
        offsets[name] = lo
        last = hi
    if offsets.keys()!=sizes.keys():
        raise ValueError('Не удалось проверить все разделы виртуального диска.')
    return lp,offsets


def assemble(root,path,folder,stop,progress):
    # lpmake only sees validated sizes. User bytes never become paths or commands.
    # Preserve the SDK disk's complete GPT, vbmeta, vendor, system_ext and product.
    progress('Проверка комплекта Android 13…')
    with formats.regular(root/ANDROID/'system.img') as template, formats.regular(path) as source:
        if not valid_base(template,stop):
            raise ValueError('Нужна исходная сборка AOSP Android 13 x86_64, ревизия 2.')
        progress('Сборка временного диска Android…')
        size = os.fstat(source.fileno()).st_size
        lp,offsets = layout(folder,size)
        output = folder/'android-disk.img'
        with lp.open('rb') as meta,output.open('xb') as disk:
            fd = disk.fileno()
            disk.truncate(DISK_SIZE)
            transfer(template.fileno(),fd,0,0,SUPER_START,stop)
            end = SUPER_START+SUPER_SIZE
            transfer(template.fileno(),fd,end,end,DISK_SIZE-end,stop)
            transfer(meta.fileno(),fd,0,SUPER_START,ALIGN,stop)
            for name,(sector,count) in SOURCE.items():
                transfer(template.fileno(),fd,SUPER_START+sector*512,SUPER_START+offsets[name],count*512,stop)
            progress('Подключение выбранного system.img…')
            transfer(source.fileno(),fd,0,SUPER_START+offsets['system'],size,stop)
            os.fchmod(fd,0o400)
        lp.unlink()
    return output


# This supervisor and adb run inside the emulator's private user, PID and
# network namespaces. No commands or file names come from a selected image.
SUPERVISOR = """
import os, subprocess, sys, time
def adb(*args,timeout=4):
    try:
        p = subprocess.run(['/usr/bin/adb',*args],capture_output=True,timeout=timeout)
        return p.stdout.strip() if not p.returncode else b''
    except subprocess.TimeoutExpired:
        return b''
adb('start-server')
with open('/work/emulator.log','wb') as log:
    p = subprocess.Popen(sys.argv[1:],stdin=subprocess.DEVNULL,stdout=log,stderr=log)
    while p.poll() is None:
        if adb('-s','emulator-5554','shell','getprop','sys.boot_completed') == b'1':
            print('LSA_ANDROID_BOOTED',flush=True)
            break
        time.sleep(1.5)
    sys.exit(p.wait())
"""


def run(image,mode,folder,stop,progress,*,ram=3072,cpus=2,headless=False):
    check(stop)
    if mode=='waydroid' and image.path==WAYDROID and not WAYDROID.is_symlink():
        subprocess.Popen(['/usr/local/bin/lsa','--gui','--home'],start_new_session=True)
        return
    root = sdk()
    if not root or mode not in ('gsi','avd') or os.geteuid()==0:
        raise ValueError('Для запуска нужен Android Emulator в обычной учётной записи.')
    if ram not in (2048,3072,4096,6144,8192) or cpus not in (2,4,6,8):
        raise ValueError('Неверные параметры виртуальной машины.')
    if not os.access('/dev/kvm',os.R_OK|os.W_OK):
        raise ValueError('KVM недоступен.')
    mem = next(int(s.split()[1]) for s in Path('/proc/meminfo').read_text().splitlines() if s.startswith('MemAvailable:'))
    if mem < (ram+1536)*1024:
        raise ValueError('Недостаточно доступной памяти. Выбери меньший объём.')
    folder = Path(folder).absolute()
    if shutil.disk_usage(folder).free < (image.size if mode=='gsi' else 0)+4*GIB:
        raise ValueError('Освободи ещё место для разделов и временных данных Android.')
    disk = None
    if mode=='gsi':
        if image.kind!='system' or image.arch!='x86_64' or image.fs!='ext4':
            raise ValueError('Выбери совместимую GSI x86_64 в формате ext4.')
        disk = assemble(root,image.path,folder,stop,progress)
    elif image.path!=root/ANDROID/'system.img':
        raise ValueError('Путь не соответствует установленному образу SDK.')
    check(stop)
    avd(folder,ram,cpus)
    args,emu,env = command(root,folder,ram,cpus,headless)
    if disk:
        args += ['--ro-bind',str(disk),f'/sdk/{ANDROID}/system.img']
    cmd = args+['/usr/bin/python3','-I','-c',SUPERVISOR,*emu]
    progress('Android запускается. Окно может оставаться пустым до минуты…')
    start = time.monotonic()
    ready = False
    with (folder/'status').open('w+b') as state, (folder/'errors').open('wb') as errors:
        with subprocess.Popen(cmd,env=env,stdin=subprocess.DEVNULL,stdout=state,stderr=errors) as p:
            try:
                while p.poll() is None:
                    if stop.wait(.35):
                        return
                    if not ready and b'LSA_ANDROID_BOOTED' in os.pread(state.fileno(),512,0):
                        ready = True
                        progress('Android загрузился. Данные этого сеанса удалятся при закрытии.')
                    if not ready and time.monotonic()-start>160:
                        raise ValueError('Нет ответа от Android. Проверь совместимость GSI с x86_64, vendor и проверкой загрузки Android 13.')
                    if shutil.disk_usage(folder).free<GIB:
                        raise ValueError('Эмулятор остановлен из-за нехватки места.')
            finally:
                if p.poll() is None:
                    p.terminate()
                    try:
                        p.wait(timeout=4)
                    except subprocess.TimeoutExpired:
                        p.kill()
                        p.wait()
            if not stop.is_set() and (not ready or p.returncode not in (0,-15,143)):
                raise RuntimeError('Android завершился до подтверждения загрузки. Проверь образ и поддержку KVM.' if not ready
                                   else 'Эмулятор завершился с ошибкой. Временный сеанс закрыт.')
