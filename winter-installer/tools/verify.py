"""Verify the shipped APK's catalog and offline content against its release metadata."""
import hashlib
import json
import sys
import zipfile
from pathlib import Path

with zipfile.ZipFile(sys.argv[1]) as apk:
    records=json.loads(apk.read('assets/catalog.json'))
    assert len(records)==len({r['key'] for r in records})
    assert {'Winter Browser','Winter Launcher','Winter Island','WinterT','WinterTube','Сигнал','Phone Case Simulator','AeroKit','LocalMind','Windows Launcher','Liquid Launcher'} <= {r['key'] for r in records}
    expected=set()
    for r in records:
        if r['file'].endswith('.geode'):
            path='assets/bundled/'+r['file']
            expected.add(path)
            data=apk.read(path)
            assert len(data)==r['size'] and hashlib.sha256(data).hexdigest()==r['sha'],r['file']
    assert expected=={p for p in apk.namelist() if p.startswith('assets/bundled/')}
    assert len(expected)>=19
    print(len(records),'entries;',len(expected),'verified offline packages')
