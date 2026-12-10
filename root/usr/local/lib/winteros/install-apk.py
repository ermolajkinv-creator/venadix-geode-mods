#!/usr/bin/python3
"""Submit a single APK to the same Android PackageInstaller service used by Waydroid."""
from pathlib import Path
from types import SimpleNamespace
import os
import shutil
import sys
import tempfile
import zipfile


def install(path):
    with zipfile.ZipFile(path) as apk:
        if not apk.getinfo('AndroidManifest.xml').file_size:
            raise ValueError('Пустой AndroidManifest.xml')
    sys.path.insert(0, '/usr/lib/waydroid')
    import tools
    from tools.interfaces import IPlatform
    args = SimpleNamespace()
    tools.prep_args(args)
    manager = tools.helpers.ipc.DBusContainerService()
    frozen = manager.GetSession()['state'] == 'FROZEN'
    if frozen:
        manager.Unfreeze()
    try:
        service = IPlatform.get_service(args)
        if service is None:
            raise RuntimeError('Служба Android недоступна')
        staging = Path(tools.config.session_defaults['waydroid_data']) / 'waydroid_tmp'
        staging.mkdir(exist_ok=True, mode=0o755)
        # Each session reads its own file, including simultaneous clicks on different APKs.
        with tempfile.NamedTemporaryFile(dir=staging, suffix='.apk') as stage:
            with path.open('rb') as source:
                shutil.copyfileobj(source, stage, length=1024*1024)
            stage.flush()
            os.fchmod(stage.fileno(), 0o644)
            result = service.installApp('/data/waydroid_tmp/' + Path(stage.name).name)
            if result != 0:
                raise RuntimeError(f'Android PackageInstaller: {result}')
    finally:
        if frozen:
            manager.Freeze()


if __name__ == '__main__':
    install(Path(sys.argv[1]))
