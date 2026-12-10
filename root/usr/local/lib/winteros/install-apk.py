#!/usr/bin/python3
"""Install one local APK in Waydroid and open its Android launcher activity."""
from pathlib import Path
from types import SimpleNamespace
import fcntl
import os
import shutil
import subprocess
import sys
import tempfile
import time

from apk_manifest import package_id


def stamp(path):
    try:
        st = path.stat()
        return (st.st_ino, st.st_mtime_ns, st.st_ctime_ns)
    except (FileNotFoundError, PermissionError):
        return None


def install_and_open(service, package, guest_path, icon, desktop, timeout=90):
    # installApp acknowledges session.commit(), before Android finishes. For an
    # update, merely observing the old installed package could start the wrong version.
    existing_label = service.getAppName(package)
    if existing_label is None:
        raise RuntimeError('Не удалось проверить пакет в Waydroid.')
    known = bool(existing_label) or bool(service.getAppInfo(package))
    old_icon = stamp(icon)
    old_desktop = stamp(desktop)
    result = service.installApp(guest_path)
    if result is None:
        raise RuntimeError('Служба Android не ответила на запрос установки.')
    if result != 0:
        raise RuntimeError(f'Android отклонил установку APK (ответ {result}).')
    deadline = time.monotonic() + timeout
    while True:
        # Waydroid refreshes /data/icons and the desktop entry upon package
        # addition/replacement. This also covers headless packages and same-version updates.
        changed = (stamp(icon) not in (None, old_icon) or stamp(desktop) not in (None, old_desktop))
        if changed or (not known and service.getAppName(package)):
            break
        if time.monotonic() >= deadline:
            raise RuntimeError('Android не подтвердил установку или обновление в отведённое время. '
                               'Проверь уведомления и список приложений Android.')
        time.sleep(0.5)

    info = service.getAppInfo(package)
    if not info or not info.get('componentClassName'):
        return False, f'Пакет {package} установлен. Waydroid не нашёл у него отдельного окна для запуска.'
    try:
        subprocess.run(['waydroid', 'app', 'launch', package], check=True)
    except (OSError, subprocess.CalledProcessError) as exc:
        raise RuntimeError('APK установлен, но команда запуска Waydroid завершилась ошибкой. '
                           'Открой приложение из меню Android.') from exc
    return True, f'Приложение установлено. Запуск {package} запрошен.'


def install(path):
    sys.path.insert(0, '/usr/lib/waydroid')
    import tools
    from tools.interfaces import IPlatform
    args = SimpleNamespace()
    tools.prep_args(args)
    manager = tools.helpers.ipc.DBusContainerService()
    session = manager.GetSession()
    if not session or not session.get('waydroid_data'):
        raise RuntimeError('Сеанс Waydroid остановлен.')
    data = Path(session['waydroid_data'])
    staging = data / 'waydroid_tmp'
    staging.mkdir(exist_ok=True, mode=0o755)
    with tempfile.NamedTemporaryFile(dir=staging, suffix='.apk') as stage:
        with path.open('rb') as source:
            shutil.copyfileobj(source, stage, length=1024*1024)
        stage.flush()
        # The ID and the installed bytes always refer to the same staged file.
        package = package_id(stage)
        os.fchmod(stage.fileno(), 0o644)
        # Serialize install confirmations, including concurrent updates of the same
        # package, and coordinate freeze/unfreeze for the whole Android session.
        runtime = Path(os.environ['XDG_RUNTIME_DIR'])
        with (runtime / 'winter-apk-launch.lock').open('a') as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            session = manager.GetSession()
            if session.get('waydroid_data') != str(data):
                raise RuntimeError('Сеанс Waydroid изменился. Открой APK ещё раз.')
            frozen = session['state'] == 'FROZEN'
            if frozen:
                manager.Unfreeze()
            launched = False
            try:
                service = IPlatform.get_service(args)
                if service is None:
                    raise RuntimeError('Служба Android недоступна.')
                launched, message = install_and_open(
                    service, package, '/data/waydroid_tmp/' + Path(stage.name).name,
                    data / 'icons' / (package + '.png'),
                    Path(session['xdg_data_home']) / 'applications' / ('waydroid.' + package + '.desktop'))
                return message
            finally:
                if frozen and not launched:
                    manager.Freeze()


if __name__ == '__main__':
    try:
        print(install(Path(sys.argv[1])))
    except Exception as exc:
        print(str(exc) or 'Не удалось связаться с Android.', file=sys.stderr)
        sys.exit(1)
