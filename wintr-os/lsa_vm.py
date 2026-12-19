"""Run an x86 boot disk in a disposable, offline QEMU window on Wintr OS."""
from contextlib import ExitStack
import fcntl
import json
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import tempfile

QEMU = '/usr/bin/qemu-system-x86_64'
IMAGE = '/usr/bin/qemu-img'
CODE = Path('/usr/share/edk2/x64/OVMF_CODE.4m.fd')
VARS = CODE.with_name('OVMF_VARS.4m.fd')
MiB = 1024**2
GiB = 1024**3


def qcow_size(fd):
    """Read only a bounded header, without opening any referenced paths."""
    header = os.pread(fd, 112, 0)
    if len(header) < 104 or header[:4] != b'QFI\xfb':
        raise ValueError('Неверный заголовок QCOW2.')
    version, backing, length, bits, size, encryption = struct.unpack_from('>IQIIQI', header, 4)
    if version not in (2, 3) or not 9 <= bits <= 21 or not 512 <= size <= 2**40 or size % 512:
        raise ValueError('Некорректный размер или неподдерживаемая версия QCOW2.')
    if backing or length or encryption:
        raise ValueError('Нужен самостоятельный QCOW2 без шифрования и базового файла.')
    start = 72
    if version == 3:
        flags = struct.unpack_from('>Q', header, 72)[0]
        if flags & ~0x19:
            raise ValueError('Внешние данные, повреждённый или неизвестный формат QCOW2.')
        start = struct.unpack_from('>I', header, 100)[0]
        if start < 104 or start % 8:
            raise ValueError('Неверный размер заголовка QCOW2.')
    first = os.pread(fd, 1 << bits, 0)
    while start + 8 <= len(first):
        ext, length = struct.unpack_from('>II', first, start)
        if ext == 0:
            return size
        if ext == 0x44415441:
            raise ValueError('Внешние данные QCOW2 не поддерживаются.')
        start += 8 + ((length + 7) & ~7)
    raise ValueError('Повреждены расширения заголовка QCOW2.')


def private_copy(src, dst, folder, stop):
    # Revalidate a stable private snapshot before giving QCOW2 metadata to QEMU.
    try:
        fcntl.ioctl(dst, getattr(fcntl, 'FICLONE', 0x40049409), src)
    except OSError:
        length = os.fstat(src).st_size
        if length > shutil.disk_usage(folder).free - 2*GiB:
            raise ValueError('Мало места для временной копии QCOW2.')
        offset = 0
        while offset < length:
            if stop.is_set():
                return
            data = os.pread(src, min(8*MiB, length-offset), offset)
            if not data or os.pwrite(dst, data, offset) != len(data):
                raise OSError('Не удалось скопировать QCOW2.')
            offset += len(data)


def parameters(kind, ram, cpus, uefi, headless):
    if kind not in ('disk','iso','qcow2'):
        raise ValueError('Для запуска нужен загрузочный IMG, QCOW2 или ISO.')
    if type(ram) is not int or not 512 <= ram <= 8192:
        raise ValueError('Память машины должна быть от 512 до 8192 МиБ.')
    if type(cpus) is not int or not 1 <= cpus <= 8:
        raise ValueError('Выбери от 1 до 8 виртуальных процессоров.')
    if type(uefi) is not bool or type(headless) is not bool:
        raise ValueError('Неизвестный режим запуска.')
    if not os.access(QEMU,os.X_OK) or not os.access(IMAGE,os.X_OK):
        raise RuntimeError('Требуются qemu-system-x86_64 и qemu-img.')
    if uefi and not (CODE.is_file() and VARS.is_file()):
        raise RuntimeError('Не найдена прошивка OVMF. Установи edk2-ovmf или выбери BIOS.')
    for line in Path('/proc/meminfo').read_text().splitlines():
        if line.startswith('MemAvailable:') and int(line.split()[1]) < (ram + 1024)*1024:
            raise ValueError('Недостаточно свободной памяти. Уменьши память машины.')
    if not headless:
        caps = subprocess.run([QEMU,'-display','help'], capture_output=True, timeout=5)
        if b'gtk' not in (caps.stdout + caps.stderr).splitlines():
            raise RuntimeError('Нет поддержки окон QEMU GTK. Нужен пакет qemu-ui-gtk.')


def block(name, driver, path, readonly=True, **extra):
    node = {'driver':driver, 'node-name':name, 'read-only':readonly,
            'file':{'driver':'file','filename':path,'read-only':readonly}, **extra}
    return ['-blockdev',json.dumps(node)]


def command(kind, ram, cpus, uefi, headless, fds, limit):
    display = 'none' if headless else 'gtk,gl=off,clipboard=off,grab-on-hover=off,zoom-to-fit=on'
    cmd = ['/usr/bin/prlimit','--core=0',f'--fsize={limit}','--', QEMU,
           '-no-user-config','-nodefaults','-name','Wintr LSA',
           '-machine', 'q35,pflash0=code,pflash1=vars' if uefi else 'q35',
           '-accel','kvm','-accel','tcg','-cpu','max','-m',str(ram),'-smp',str(cpus),
           '-nic','none','-monitor','none','-serial','none','-parallel','none',
           '-sandbox','on,obsolete=deny,elevateprivileges=deny,spawn=deny,resourcecontrol=deny',
           '-display',display,'-device','VGA','-device','qemu-xhci','-device','usb-tablet']
    for number, fd in fds.items():
        cmd += ['-add-fd',f'fd={fd},set={number}']
    if uefi:
        cmd += block('code','raw',str(CODE)) + block('vars','raw','/dev/fdset/2',False)
    if kind == 'qcow2':
        cmd += block('base','qcow2','/dev/fdset/1',backing=None)
    else:
        cmd += block('base','raw','/dev/fdset/1')
    if kind == 'iso':
        cmd += ['-device','ide-cd,drive=base,bus=ide.0,bootindex=1']
    else:
        cmd += block('virtual','qcow2','/dev/fdset/3',False,backing='base')
        cmd += ['-device','ide-hd,drive=virtual,bus=ide.0,bootindex=1']
    return cmd


def run(path, kind, scratch, stop, progress, *, uefi=True, ram=3072, cpus=2, headless=False):
    """Block until QEMU exits, the window closes, or stop is set."""
    if stop.is_set():
        return
    if os.geteuid() == 0:
        raise PermissionError('Запускай LSA без sudo.')
    parameters(kind,ram,cpus,uefi,headless)
    with ExitStack() as stack:
        folder = Path(stack.enter_context(tempfile.TemporaryDirectory(dir=scratch))).absolute()

        def temporary():
            return stack.enter_context(tempfile.TemporaryFile(dir=folder))

        def readonly(name):
            fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
            stack.callback(os.close, fd)
            return fd

        if not stat.S_ISREG(Path(path).lstat().st_mode):
            raise ValueError('Выбери обычный локальный файл образа.')
        source = readonly(path)
        info = os.fstat(source)
        size = info.st_size
        if not stat.S_ISREG(info.st_mode) or size < 512:
            raise ValueError('Нужен непустой образ диска.')
        if kind == 'qcow2':
            qcow_size(source)
            progress('Подготовка временной копии QCOW2…')
            snapshot = temporary()
            private_copy(source,snapshot.fileno(),folder,stop)
            if stop.is_set():
                return
            source = stack.enter_context(open(f'/proc/self/fd/{snapshot.fileno()}','rb')).fileno()
            size = qcow_size(source)
        fds = {1:source}
        if uefi:
            variables = temporary()
            variables.write(VARS.read_bytes())
            variables.flush()
            fds[2] = variables.fileno()
        limit = min(8*GiB, shutil.disk_usage(folder).free - GiB)
        if limit < 128*MiB:
            raise ValueError('Освободи не менее 1,2 ГиБ для временных файлов.')
        if kind != 'iso':
            overlay = temporary()
            fds[3] = overlay.fileno()
            result = subprocess.run([IMAGE, 'create','-q','-f','qcow2',f'/proc/self/fd/{fds[3]}',str(size)],
                                    pass_fds=(fds[3],),capture_output=True, timeout=10)
            if result.returncode:
                raise RuntimeError('Не удалось создать временный слой записи QEMU.')
        cmd = command(kind,ram,cpus,uefi,headless,fds,limit)
        env = {k:os.environ[k] for k in ('DISPLAY','WAYLAND_DISPLAY','XDG_RUNTIME_DIR','XAUTHORITY','LANG')
               if k in os.environ}
        env.update(HOME=str(folder), TMPDIR=str(folder), PATH='/usr/bin', NO_AT_BRIDGE='1',
                   GSETTINGS_BACKEND='memory', GIO_USE_VFS='local')
        if stop.is_set():
            return
        errors = temporary()
        with subprocess.Popen(cmd, cwd=folder, env=env, pass_fds=tuple(fds.values()),
                              stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=errors) as proc:
            try:
                progress('QEMU · '+('UEFI' if uefi else 'BIOS')+' · Без сети. Изменения временные.')
                while proc.poll() is None:
                    if stop.wait(.2):
                        return
                    if shutil.disk_usage(folder).free < 512*MiB:
                        raise RuntimeError('Машина остановлена из-за нехватки места.')
            finally:
                if proc.poll() is None:
                    proc.terminate()
                    try:
                        proc.wait(timeout=4)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait()
            if proc.returncode and not stop.is_set():
                text = os.pread(errors.fileno(),1024,0).decode('utf-8','replace')
                msg = ''.join(c if c.isprintable() else ' ' for c in text).strip()
                raise RuntimeError(f'Ошибка QEMU ({proc.returncode}). '+msg[:450])
