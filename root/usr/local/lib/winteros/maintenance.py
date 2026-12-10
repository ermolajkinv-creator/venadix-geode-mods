"""Local diagnostics and backups for the WinterOS control center."""
import hashlib
import os
import shutil
import stat
import subprocess
import tempfile
import zipfile
from pathlib import Path, PurePosixPath

# Only desktop preferences the user can safely carry between installations.
FILES = {"kdeglobals", "kwinrc", "kglobalshortcutsrc", "plasmarc", "kcminputrc",
         "bspwm/bspwmrc", "sxhkd/sxhkdrc", "river/init", "openbox/rc.xml", "mango/config.conf",
         "i3/config", "sway/config", "niri/config.kdl", "spectrwm/spectrwm.conf",
         "winteros/favorites.txt", "mimeapps.list"}
DIRS = {"hypr", "waybar", "fuzzel", "mako", "xfce4/xfconf/xfce-perchannel-xml"}
LIMIT = 64 * 1024 * 1024

def config_dir():
    return Path(os.environ.get("XDG_CONFIG_HOME") or Path.home()/".config")

def allowed(name):
    rel = PurePosixPath(name)
    return (not rel.is_absolute() and rel.as_posix() == name and ".." not in rel.parts
            and (name in FILES or any(name.startswith(d + "/") for d in DIRS)))

def checked(root, name):
    if not allowed(name):
        raise ValueError(f"Недопустимый путь в архиве: {name}")
    file = root/name
    if any(p.is_symlink() for p in (file, *file.parents) if p != root and root in p.parents):
        raise ValueError(f"Путь содержит ссылку: {name}")
    return file

def atomic_write(path, data, mode=0o600):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
        tmp = Path(out.name)
        try:
            os.fchmod(out.fileno(), mode)
            out.write(data)
            out.flush()
            os.fsync(out.fileno())
            out.close()
            os.replace(tmp, path)
        finally:
            tmp.unlink(missing_ok=True)

def backup(destination, root=None):
    root = root or config_dir()
    names = set(FILES)
    for folder in DIRS:
        if not (root/folder).is_symlink():
            for parent, _, files in os.walk(root/folder, followlinks=False):
                names.update((Path(parent)/s).relative_to(root).as_posix() for s in files)
    picked = []
    total = 0
    for name in sorted(names):
        try:
            file = checked(root, name)
        except ValueError:
            continue
        if file.is_file():
            total += file.stat().st_size
            if total > LIMIT or len(picked) >= 4096:
                raise ValueError("Настройки превышают лимит архива (64 МиБ или 4096 файлов).")
            picked.append((name,file))
    if not picked:
        raise ValueError("В этой учётной записи пока нет подходящих файлов настроек.")
    destination = Path(destination)
    with tempfile.NamedTemporaryFile(dir=destination.parent, delete=False) as tmp:
        path = Path(tmp.name)
    try:
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
            z.comment = b"WinterOS desktop settings v1"
            for name, file in picked:
                z.write(file, name)
        os.replace(path, destination)
    finally:
        path.unlink(missing_ok=True)
    return f"Сохранено файлов: {len(picked)}\n{destination}"

def restore(source, root=None):
    root = root or config_dir()
    root.mkdir(exist_ok=True, parents=True)
    changes = []
    with zipfile.ZipFile(source) as z:
        entries = z.infolist()
        if (z.comment != b"WinterOS desktop settings v1" or not 0 < len(entries) <= 4096
                or len({e.filename for e in entries}) != len(entries)
                or sum(e.file_size for e in entries) > LIMIT):
            raise ValueError("Выберите архив настроек, созданный в WinterOS.")
        for item in entries:
            path = checked(root, item.filename)
            if path.exists() and not path.is_file():
                raise ValueError(f"На месте файла находится каталог: {path}")
            mode = (item.external_attr >> 16) & 0o777
            # Keep execute permission for startup scripts, private access for settings.
            changes.append((path,z.read(item),0o700 if mode & 0o100 else 0o600))
    state = Path(os.environ.get("XDG_STATE_HOME") or Path.home()/".local/state")/"winteros"
    state.mkdir(parents=True, exist_ok=True)
    previous = Path(tempfile.mkdtemp(prefix="before-restore-", dir=state))
    written = []
    try:
        for path, data, mode in changes:
            original = previous/path.relative_to(root)
            if path.exists():
                original.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, original)
            atomic_write(path,data,mode)
            written.append((path,original))
    except BaseException:
        for path,original in reversed(written):
            if original.exists():
                atomic_write(path, original.read_bytes(), stat.S_IMODE(original.stat().st_mode))
            else:
                path.unlink(missing_ok=True)
        raise
    return f"Восстановлено файлов: {len(changes)}\nПредыдущие версии: {previous}\nНовые настройки полностью применятся при следующем входе."

def command(args, timeout=30):
    if not shutil.which(args[0]):
        return f"Команда {args[0]} отсутствует."
    try:
        result = subprocess.run(args, stdin=subprocess.DEVNULL, capture_output=True, text=True,
                                errors="replace", timeout=timeout)
    except subprocess.TimeoutExpired:
        return "Проверка превысила отведённое время."
    text = (result.stdout + result.stderr).strip()
    if not text:
        return "Записей нет." if result.returncode == 0 else f"Код завершения: {result.returncode}"
    return text

def digest(file):
    with open(file, "rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()

def largest():
    raw = subprocess.run(["du","-x","-B1","--max-depth=1","--null","--",str(Path.home())],
                         capture_output=True,timeout=240)
    entries = []
    for line in os.fsdecode(raw.stdout).split("\0"):
        size,sep,name = line.partition("\t")
        if sep and name != str(Path.home()) and size.isdigit():
            entries.append((int(size),name))
    lines = [f"{size/2**30:7.2f} ГиБ   {name}" for size,name in sorted(entries,reverse=True)[:25]]
    if raw.returncode:
        lines.append("Часть папок недоступна для чтения.")
    return "\n".join(lines) or "Домашняя папка пуста."

def battery(root=Path("/sys/class/power_supply")):
    lines = []
    for dev in sorted(root.glob("*")):
        def read(key):
            try: return (dev/key).read_text().strip()
            except OSError: return ""
        if read("type") != "Battery": continue
        lines.append(f"{dev.name}   {read('model_name')}")
        for key,label,unit in [("capacity","Заряд","%"),("status","Состояние",""),("cycle_count","Циклы","")]:
            val = read(key)
            if val: lines.append(f"{label}: {val}{unit}")
        for kind in ("energy","charge"):
            now,design = read(kind+"_full"), read(kind+"_full_design")
            if now.isdigit() and design.isdigit() and int(design):
                lines.append(f"Полная ёмкость от заводской: {100*int(now)/int(design):.0f}%")
                break
    return "\n".join(lines) or "Система не сообщает о наличии аккумулятора."

CHECKS = {
    "space": ("Свободное место", lambda: command(["df","-h","-x","tmpfs","-x","devtmpfs","-x","squashfs"])),
    "large": ("Крупные папки в домашнем каталоге", largest),
    "drives": ("Диски и флешки", lambda: command(["lsblk","-o","NAME,SIZE,TYPE,FSTYPE,FSAVAIL,LABEL,MOUNTPOINTS"])),
    "failed": ("Службы, которые не запустились", lambda: command(["systemctl","--failed","--no-pager","--plain"])+"\n\nСлужбы пользователя\n"+command(["systemctl","--user","--failed","--no-pager","--plain"])),
    "boot": ("Ошибки текущей загрузки", lambda: command(["journalctl","-b","-p","err","-n","80","--no-pager"])),
    "previous": ("Ошибки предыдущей загрузки", lambda: command(["journalctl","-b","-1","-p","err","-n","80","--no-pager"])),
    "network": ("Сеть и подключение", lambda: command(["nmcli","device","status"])+"\n\n"+command(["ip","-brief","address"])+"\n\n"+command(["ip","route","show","default"])),
    "sound": ("Динамики и микрофоны", lambda: command(["wpctl","status"])),
    "power": ("Заряд и износ батареи", battery),
    "graphics": ("Видеокарты и драйверы", lambda: command(["lspci","-nnk","-d","::0300"])+"\n"+command(["lspci","-nnk","-d","::0302"])),
    "packages": ("Список установленных программ", lambda: command(["pacman","-Qe"])+"\n\nFlatpak\n"+command(["flatpak","list","--app","--columns=application,version"])),
}
