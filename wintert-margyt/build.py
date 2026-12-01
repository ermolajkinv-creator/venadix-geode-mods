"""Build the unsigned WinterT fork from the official v2.4.1 APK and pristine source tree."""
import argparse
import hashlib
import json
import struct
import io
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

from PIL import Image
from icon import legacy_icon
from identity import separate_manifest, separate_table
from resources import Table, u32

HERE = Path(__file__).resolve().parent
BASE = 'e0ccdc21cb91ac79e7931cb03de7862ff332f83415b7ebdb3669fcb4b6b221a0'
LIBS = {'dexlib.jar': '5a5c8982d8bd7d6e3bb1a0713049e3c78b719ec32b20f6b619885cec30a0dd61',
        'guava.jar': '686404f2d1d4d221911f96bd627ff60dac2226a5dfa6fb8ba517073eb97ec0ef'}
def run(*cmd, **kw):
    subprocess.run(list(map(str, cmd)), check=True, **kw)
def verify(path, expected):
    with open(path, 'rb') as f:
        if hashlib.file_digest(f, 'sha256').hexdigest() != expected:
            raise ValueError('Unexpected file hash: ' + str(path))
def build(args, tmp):
    verify(args.base, BASE)
    for name, digest in LIBS.items():
        verify(args.deps/name, digest)
    src = tmp/'source'
    shutil.copytree(args.source/'inject', src/'inject')
    for diff in sorted((HERE/'edits').glob('*.patch')):
        with diff.open('rb') as stream:
            run('patch','-p1',cwd=src,stdin=stream)
    java_root = src/'inject/java/cat/narezany/margyt'
    for local_source in (HERE/'src').glob('*.java'):
        shutil.copy(local_source, java_root/local_source.name)
    sdk = Path(os.environ['ANDROID_HOME'])
    bt = sdk/'build-tools/35.0.0'
    android = sdk/'platforms/android-35/android.jar'
    shared = HERE.parent/'winter-android-common/src/gmd/wintersnow/integration/WinterIntegration.java'
    dest = src/'inject/java/gmd/wintersnow/integration'
    dest.mkdir(parents=True, exist_ok=True)
    shutil.copy(shared, dest/shared.name)
    stubs, classes = tmp/'stubs', tmp/'classes'
    for folder, output, cp in [('stubs', stubs, str(android)), ('java', classes, f'{android}:{stubs}')]:
        output.mkdir()
        sources = sorted((src/'inject'/folder).rglob('*.java'))
        run('javac','--release','17','-encoding','UTF-8','-nowarn','-cp',cp,'-d',output,*sources)
    subset = tmp/'changed.jar'
    with zipfile.ZipFile(subset, 'w') as archive:
        for path in sorted(classes.rglob('*.class')):
            if path.stem.split('$')[0] in ('WinterIntegration','Plugins','SettingsActivity','SettingsRow','Updater','WinterTools','WinterLibrary'):
                archive.write(path,path.relative_to(classes))
    dex = tmp/'dex'
    dex.mkdir()
    run('java','-cp',bt/'lib/d8.jar','com.android.tools.r8.D8','--release','--min-api','23','--lib',android,
        '--classpath',classes,'--classpath',stubs,'--output',dex,subset)
    cp = os.pathsep.join(str(args.deps/n) for n in LIBS)
    run('javac','-cp',cp,'-d',tmp,HERE/'Merge.java')
    icon = tmp/'res/drawable/winter.xml'
    icon.parent.mkdir(parents=True)
    shutil.copy(HERE/'art/winter.xml',icon)
    (tmp/'manifest.xml').write_text('<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="winter.art"><application/></manifest>')
    run(bt/'aapt2','compile','--dir',tmp/'res','-o',tmp/'icons.zip')
    run(bt/'aapt2','link','-I',android,'--manifest',tmp/'manifest.xml','-o',tmp/'icons.apk',tmp/'icons.zip')
    with zipfile.ZipFile(tmp/'icons.apk') as z:
        vector = z.read('res/drawable/winter.xml')
    with zipfile.ZipFile(args.base) as z:
        (tmp/'old.dex').write_bytes(z.read('classes58.dex'))
        table = json.loads((HERE/'ui-strings.json').read_text())
        with (tmp/'labels.bin').open('wb') as labels:
            for pair in table.items():
                for text in pair:
                    encoded = text.encode('utf-8')
                    labels.write(struct.pack('>I', len(encoded)))
                    labels.write(encoded)
        run('java','-cp',cp+os.pathsep+str(tmp),'Merge',tmp/'old.dex',dex/'classes.dex',tmp/'new.dex',tmp/'labels.bin')
        raw = z.read('resources.arsc')
        t = Table(raw)
        changes = {'AndroidManifest.xml': separate_manifest(z.read('AndroidManifest.xml')),
                   'resources.arsc': separate_table(raw), 'classes58.dex': (tmp/'new.dex').read_bytes()}
        for rid, typ, off, _ in t.entries():
            if rid == 0x7f0e0002 and typ == 3:
                name = t.pool.text(u32(t.b,off))
                changes[name] = vector if name.endswith('.xml') else legacy_icon(Image.open(io.BytesIO(z.read(name))).width)
        with zipfile.ZipFile(tmp/'unsigned.apk','w') as out:
            for entry in z.infolist():
                name = entry.filename
                if re.fullmatch(r'META-INF/(?:[^/]+\.(?:SF|RSA|EC|DSA)|MANIFEST\.MF)', name, re.I):
                    continue
                new = zipfile.ZipInfo(name, entry.date_time)
                new.compress_type = entry.compress_type
                new.external_attr = entry.external_attr
                if name in changes:
                    out.writestr(new, changes[name])
                else:
                    with z.open(entry) as inp, out.open(new,'w') as dest:
                        shutil.copyfileobj(inp,dest,1024*1024)
    run(bt/'zipalign','-f','-P','16','4',tmp/'unsigned.apk',args.output)

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('base','source','deps','output'):
        parser.add_argument(name, type=lambda s: Path(s).resolve())
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as work:
        build(args,Path(work))
