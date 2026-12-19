"""Run an x86_64 or ARM64 system partition in a temporary Android 13 AVD."""
import os
from pathlib import Path
import hashlib
import re
import shutil
import subprocess
import time

import lsa_formats as formats
import lsa_arm as arm

ANDROID = Path('system-images/android-33/default/x86_64')
SDK = Path.home()/'.local/share/wintr-android-sdk'
WAYDROID = Path('/usr/share/waydroid-extra/images/system.img')
BWRAP = '/usr/bin/bwrap'
NAME = 'Wintr_LSA'
GIB = 1024**3


DISPLAYS = {'540 × 960':(540,960,240), '720 × 1280':(720,1280,320), '1080 × 1920':(1080,1920,480)}


def platform_dir(arch):
    if arch not in ('arm64','x86_64'):
        raise ValueError('Выбери ARM64 или x86_64.')
    return arm.ANDROID if arch=='arm64' else ANDROID


def sdk(arch='x86_64'):
    android = platform_dir(arch)
    engine = arm.ENGINE if arch=='arm64' else 'emulator/emulator'
    for path in (SDK, Path.home()/'Android/Sdk', Path('/opt/android-sdk')):
        if (os.access(path/engine,os.X_OK) and
                all((path/android/f).is_file() for f in ('kernel-ranchu','system.img','ramdisk.img','vendor.img'))):
            return path
    return None


def sdk_disk(image):
    if image.kind=='disk':
        for arch in ('x86_64','arm64'):
            root = sdk(arch)
            if root and image.path==root/platform_dir(arch)/'system.img':
                return arch
    return None


def example(arch='x86_64'):
    root = sdk(arch)
    if root:
        sample = root/('lsa/arm64/system.img' if arch=='arm64' else 'lsa/system.img')
        if sample.is_file() and not sample.is_symlink():
            return sample
        return root/platform_dir(arch)/'system.img'
    return WAYDROID if arch=='x86_64' and WAYDROID.is_file() else None


def compatibility(image, plan):
    if image.path==WAYDROID and WAYDROID.is_file() and not WAYDROID.is_symlink():
        return plan('waydroid','Это установленная система Waydroid. Кнопка откроет твой обычный Android с его приложениями и данными.')
    disk = sdk_disk(image)
    arch = disk or image.arch
    if arch not in ('x86_64','arm64'):
        return plan('','Для Android нужен system.img с подтверждённой архитектурой ARM64 или x86_64.')
    if not disk:
        if 'waydroid' in image.label.lower():
            return plan('','Эта сборка рассчитана на Waydroid. Выбери совместимую GSI или загрузочный диск.')
        if image.kind!='system' or image.fs!='ext4':
            return plan('','Этот профиль принимает Android system.img в ext4.')
        if not 0<image.size<=MAX_SYSTEM or image.size%4096:
            return plan('','Для этого профиля нужен размер до 3500 МиБ, кратный 4096 байтам.')
    if not sdk(arch):
        return plan('',f'Нужны Android Emulator с движком {arch} и Android 13 AOSP для этой архитектуры.')
    if arch=='x86_64' and not os.access('/dev/kvm',os.R_OK|os.W_OK):
        return plan('','Для Android x86_64 нужен доступ к KVM.')
    tools = ('bwrap','adb') if disk else ('bwrap','adb','lpmake','lpdump')
    if not all(os.access('/usr/bin/'+tool,os.X_OK) for tool in tools):
        return plan('','Для запуска установи bubblewrap и android-tools.')
    cpu = 'x86_64 · KVM.'
    if arch=='arm64':
        cpu = 'ARM64 · Экспериментальный запуск. Загрузка может занять более 20 минут. Возможны перезапуски Android.'
        if image.path==example('arm64'):
            cpu = 'ARM64 · Эксперимент. В тесте этот образ не дошёл до рабочего стола. Для проверки выбери x86_64.'
    return plan('avd' if disk else 'gsi',f'Android 13 · {cpu} Без сети. Данные сеанса временные.'+
                ('' if disk else ' Нужна совместимость с vendor и проверкой загрузки Android 13.'))


def avd(folder,ram,cpus,arch='x86_64',display=None):
    if display is None:
        display = '540 × 960' if arch=='arm64' else '720 × 1280'
    width,height,density = DISPLAYS[display]
    android = platform_dir(arch)
    home = folder/'home'
    data = home/'.android/avd'
    device = data/(NAME+'.avd')
    device.mkdir(parents=True,mode=0o700)
    (data/(NAME+'.ini')).write_text(
        f'avd.ini.encoding=UTF-8\npath=/work/home/.android/avd/{NAME}.avd\npath.rel=avd/{NAME}.avd\ntarget=android-33\n')
    (device/'config.ini').write_text(f"""AvdId={NAME}
avd.ini.displayname=Wintr LSA
avd.ini.encoding=UTF-8
image.sysdir.1={android}/
tag.id=default
tag.display=Default
abi.type={android.name}
hw.cpu.arch={arch}
hw.cpu.ncore={cpus}
hw.ramSize={ram}
hw.keyboard=yes
hw.audioInput=no
hw.audioOutput=no
hw.gps=no
hw.camera.back=none
hw.camera.front=none
hw.lcd.height={height}
hw.lcd.width={width}
hw.lcd.density={density}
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
    qt = home/'.config/Android Open Source Project'
    qt.mkdir(parents=True,mode=0o700)
    # Display the software-emulation notice in LSA itself. Keep clipboard private.
    (qt/'Emulator.conf').write_text('[set]\nclipboardSharing=false\nshowAvdArchWarning=false\n')


def command(root,folder,ram,cpus,headless,arch='x86_64'):
    android = platform_dir(arch)
    env = dict(PATH='/usr/bin:/sdk/platform-tools',HOME='/work/home',LANG='C.UTF-8',USER='wintr',
               ANDROID_HOME='/sdk',ANDROID_SDK_ROOT='/sdk',ANDROID_AVD_HOME='/work/home/.android/avd',
               ANDROID_EMULATOR_HOME='/work/home/.android',XDG_RUNTIME_DIR='/run/user',
               QT_QPA_PLATFORM='offscreen' if headless else 'xcb',TMPDIR='/tmp',
               ANDROID_EMULATOR_USE_SYSTEM_LIBS='1')
    args = [BWRAP,'--die-with-parent','--unshare-all','--new-session',
            '--ro-bind','/usr/bin','/usr/bin','--ro-bind','/usr/lib','/usr/lib',
            '--ro-bind','/usr/share','/usr/share','--symlink','usr/bin','bin','--symlink','usr/lib','lib',
            '--symlink','usr/lib','lib64','--symlink','lib','/usr/lib64',
            '--dev','/dev','--proc','/proc',
            '--tmpfs','/dev/shm','--tmpfs','/tmp','--dir','/run','--perms','0700','--dir','/run/user',
            '--ro-bind','/sys/devices/system/cpu','/sys/devices/system/cpu',
            '--ro-bind','/etc/fonts','/etc/fonts','--ro-bind','/etc/localtime','/etc/localtime',
            '--ro-bind',str(root),'/sdk','--bind',str(folder),'/work','--chdir','/work']
    if arch=='x86_64':
        args += ['--dev-bind','/dev/kvm','/dev/kvm']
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
    emulator = ['/sdk/emulator/emulator','-avd',NAME,'-sysdir',f'/sdk/{android}','-system',f'/sdk/{android}/system.img',
                '-memory',str(ram),'-cores',str(cpus),'-gpu','swiftshader','-no-snapshot',
                '-no-audio','-no-boot-anim','-no-metrics','-no-window' if headless else '-no-skin']
    if arch=='arm64':
        arm.configure(emulator,env,headless)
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


def valid_base(src,stop,expected=BASE_SHA):
    if os.fstat(src.fileno()).st_size!=DISK_SIZE:
        return False
    sha=hashlib.sha256()
    while part:=src.read(4*ALIGN):
        check(stop)
        sha.update(part)
    return sha.hexdigest()==expected


def layout(folder,size,parts=SOURCE):
    if not 0<size<=MAX_SYSTEM or size%4096:
        raise ValueError('Нужен образ ext4 размером до 3500 МиБ, кратным 4096 байтам.')
    sizes = {k:v[1]*512 for k,v in parts.items()}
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


def assemble(root,path,folder,stop,progress,arch='x86_64'):
    android = platform_dir(arch)
    parts,sha = (arm.SOURCE,arm.BASE_SHA) if arch=='arm64' else (SOURCE,BASE_SHA)
    # lpmake only sees validated sizes. User bytes never become paths or commands.
    # Preserve the SDK disk's complete GPT, vbmeta, vendor, system_ext and product.
    progress('Проверка комплекта Android 13…')
    with formats.regular(root/android/'system.img') as template, formats.regular(path) as source:
        if not valid_base(template,stop,sha):
            raise ValueError(f'Нужна исходная сборка AOSP Android 13 {arch}, ревизия 2.')
        progress('Сборка временного диска Android…')
        size = os.fstat(source.fileno()).st_size
        lp,offsets = layout(folder,size,parts)
        output = folder/'android-disk.img'
        with lp.open('rb') as meta,output.open('xb') as disk:
            fd = disk.fileno()
            disk.truncate(DISK_SIZE)
            transfer(template.fileno(),fd,0,0,SUPER_START,stop)
            end = SUPER_START+SUPER_SIZE
            transfer(template.fileno(),fd,end,end,DISK_SIZE-end,stop)
            transfer(meta.fileno(),fd,0,SUPER_START,ALIGN,stop)
            for name,(sector,count) in parts.items():
                transfer(template.fileno(),fd,SUPER_START+sector*512,SUPER_START+offsets[name],count*512,stop)
            progress('Подключение выбранного system.img…')
            transfer(source.fileno(),fd,0,SUPER_START+offsets['system'],size,stop)
            os.fchmod(fd,0o400)
        lp.unlink()
    return output


# This supervisor and adb run inside the emulator's private user, PID and
# network namespaces. No commands or file names come from a selected image.
SUPERVISOR = '''
"""Supervisor in the emulator's private PID and network namespaces."""
import subprocess
import sys
import time


def adb(*args, timeout=6):
    try:
        p = subprocess.run(['/usr/bin/adb',*args],capture_output=True,timeout=timeout)
        return p.stdout.strip() if not p.returncode else None
    except subprocess.TimeoutExpired:
        return None


def guest(*args):
    return adb('-s','emulator-5554',*args,timeout=15)


def prop(name):
    return guest('shell','getprop',name)


def art_profile():
    # The AOSP 13 ARM64 SDK's precompiled services.odex can crash under TCG.
    # This transient ART setting is for an isolated, debuggable AVD only.
    if prop('ro.debuggable')!=b'1' or prop('ro.build.version.sdk')!=b'33':
        return
    if prop('dalvik.vm.extra-opts')!=b'':
        return
    print('LSA_ART',flush=True)
    try:
        guest('root')
        time.sleep(2)
        guest('wait-for-device')
        if guest('shell','id','-u')!=b'0':
            return
        try:
            guest('shell','stop')
            guest('shell','setprop','dalvik.vm.usejit','false')
            guest('shell','setprop','dalvik.vm.extra-opts','-Xint')
            return prop('dalvik.vm.extra-opts')==b'-Xint'
        finally:
            guest('shell','start')
    finally:
        guest('unroot')
        time.sleep(2)
        guest('wait-for-device')
        if guest('shell','id','-u')!=b'2000':
            print('LSA_ADB_ERROR',flush=True)
            raise RuntimeError('Guest debugging session did not finish.')


WATCHDOG = 'system_server_watchdog_timeout_ms'


def allow_slow_boot():
    # This applies to Android's main handler in the temporary AVD. Keep
    # the watchdog running. Never copy a value supplied by an image into adb.
    if guest('shell','service','check','settings')!=b'Service settings: found':
        return None
    old = guest('shell','settings','get','global',WATCHDOG)
    if old not in (b'null',b'60000'):
        return None
    if guest('shell','settings','put','global',WATCHDOG,'480000')==b'':
        return old


def restore_wait(old):
    if old==b'null':
        guest('shell','settings','delete','global',WATCHDOG)
    elif old==b'60000':
        guest('shell','settings','put','global',WATCHDOG,'60000')


def main():
    adb('start-server')
    slow = False
    original = None
    with open('/work/emulator.log','wb') as log:
        command = sys.argv[1:]
        interpret = command[0]=='--interpret'
        if interpret:
            command = command[1:]
        p = subprocess.Popen(command,stdin=subprocess.DEVNULL,stdout=log,stderr=log)
        arm = command[0].endswith(('qemu-system-aarch64','qemu-system-aarch64-headless'))
        if arm:
            while p.poll() is None and not prop('ro.build.version.release'):
                time.sleep(2)
            if p.poll() is None and prop('sys.boot_completed')!=b'1':
                if interpret:
                    slow = art_profile()
                print('LSA_SERVICES',flush=True)
        last_pid = None
        restarts = 0
        while p.poll() is None:
            if prop('sys.boot_completed')==b'1':
                restore_wait(original)
                print('LSA_ANDROID_BOOTED',flush=True)
                break
            if arm:
                pid = guest('shell','pidof','system_server')
                if pid and pid.isdigit() and pid!=last_pid:
                    if last_pid:
                        restarts += 1
                    if restarts>=3:
                        print('LSA_CRASH_LOOP',flush=True)
                        p.terminate()
                        return 1
                    last_pid = pid
                    print('LSA_SYSTEM',flush=True)
                if slow and pid and original is None:
                    original = allow_slow_boot()
                    if original is not None:
                        print('LSA_SETTINGS',flush=True)
            time.sleep(8 if arm else 1.5)
        return p.wait()


if __name__=='__main__':
    sys.exit(main())
'''


def boot_status(state):
    flags = os.pread(state.fileno(),512,0)
    if b'LSA_ADB_ERROR' in flags:
        raise RuntimeError('Не удалось завершить отладку внутри Android. Сеанс закрыт.')
    if b'LSA_CRASH_LOOP' in flags:
        raise ValueError('Системные службы Android перезапускаются. Проверь совместимость GSI.')
    return flags


def run(image,mode,folder,stop,progress,*,ram=None,cpus=2,headless=False,display=None,interpret=False):
    check(stop)
    if mode=='waydroid' and image.path==WAYDROID and not WAYDROID.is_symlink():
        subprocess.Popen(['/usr/local/bin/lsa','--gui','--home'],start_new_session=True)
        return
    arch = sdk_disk(image) if mode=='avd' else image.arch
    android = platform_dir(arch)
    root = sdk(arch)
    if display is not None and display not in DISPLAYS:
        raise ValueError('Неизвестный размер экрана Android.')
    if not root or mode not in ('gsi','avd') or os.geteuid()==0:
        raise ValueError('Для запуска нужен Android Emulator в обычной учётной записи.')
    if ram is None:
        ram = 2048 if arch=='arm64' else 3072
    # Android Emulator maps goldfish_pstore at 0xff018000. With virt RAM
    # starting at 0x40000000 a 3 GiB guest would overlap that device.
    if arch=='arm64' and ram!=2048:
        raise ValueError('Для Android ARM64 выбери 2 ГиБ памяти.')
    if ram not in (2048,3072,4096,6144,8192) or cpus not in (2,4,6,8):
        raise ValueError('Неверные параметры виртуальной машины.')
    if arch=='x86_64' and not os.access('/dev/kvm',os.R_OK|os.W_OK):
        raise ValueError('KVM недоступен.')
    mem = next(int(s.split()[1]) for s in Path('/proc/meminfo').read_text().splitlines() if s.startswith('MemAvailable:'))
    if mem < (ram+1536)*1024:
        raise ValueError('Недостаточно доступной памяти. Выбери меньший объём.')
    folder = Path(folder).absolute()
    if shutil.disk_usage(folder).free < (image.size if mode=='gsi' else 0)+4*GIB:
        raise ValueError('Освободи ещё место для разделов и временных данных Android.')
    disk = None
    if mode=='gsi':
        if image.kind!='system' or image.fs!='ext4':
            raise ValueError('Выбери совместимую GSI в формате ext4.')
        disk = assemble(root,image.path,folder,stop,progress,arch)
    elif image.path!=root/android/'system.img':
        raise ValueError('Путь не соответствует установленному образу SDK.')
    check(stop)
    avd(folder,ram,cpus,arch,display)
    args,emu,env = command(root,folder,ram,cpus,headless,arch)
    if disk:
        args += ['--ro-bind',str(disk),f'/sdk/{android}/system.img']
    profile = ['--interpret'] if arch=='arm64' and interpret else []
    cmd = args+['/usr/bin/python3','-I','-c',SUPERVISOR,*profile,*emu]
    timeout = 3600 if arch=='arm64' else 160
    next_report = 0
    start = time.monotonic()
    ready = False
    with (folder/'status').open('w+b') as state, (folder/'errors').open('wb') as errors:
        with subprocess.Popen(cmd,env=env,stdin=subprocess.DEVNULL,stdout=state,stderr=errors) as p:
            try:
                while p.poll() is None:
                    if stop.wait(.35):
                        return
                    flags = boot_status(state) if not ready else b''
                    if b'LSA_ANDROID_BOOTED' in flags:
                        ready = True
                        progress('Android загрузился. Данные этого сеанса удалятся при закрытии.')
                    elapsed = int(time.monotonic()-start)
                    if not ready and elapsed>timeout:
                        raise ValueError(f'Нет ответа от Android за {timeout//60} мин. Проверь совместимость GSI с {arch}, vendor и проверкой загрузки Android 13.')
                    if not ready and elapsed>=next_report:
                        phase = ('Применение настроек Android' if b'LSA_SETTINGS' in flags else
                                 'Запуск системных служб' if b'LSA_SYSTEM' in flags else
                                 'Инициализация Android' if b'LSA_SERVICES' in flags else
                                 'Подготовка ART' if b'LSA_ART' in flags else 'Загрузка Android')
                        progress(f'{phase} · {elapsed//60:02}:{elapsed%60:02}. Окно может оставаться пустым.')
                        next_report = elapsed+1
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
            if not stop.is_set() and not ready:
                ready = b'LSA_ANDROID_BOOTED' in boot_status(state)
            if not stop.is_set() and (not ready or p.returncode not in (0,-15,143)):
                raise RuntimeError('Android завершился до подтверждения загрузки. Проверь совместимость образа и компонентов Android SDK.' if not ready
                                   else 'Эмулятор завершился с ошибкой. Временный сеанс закрыт.')
