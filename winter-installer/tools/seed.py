"""Generate verified release entries. Requires GitHub CLI access to the catalog repositories."""
import json
import re
import subprocess
from pathlib import Path
from zipfile import ZipFile, ZipInfo

OWNER = 'ermolajkinv-creator'
MONO = 'venadix-geode-mods'
REPOS = [MONO, 'LocalMind', 'PhoneCaseSimulator', 'Windows-Launcher', 'Liquid-launcher', 'AeroKit']
ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / 'app/src/main/assets'
TITLES = [('winterbrowser', 'Winter Browser'), ('wintert-', 'WinterT'), ('winter-launcher', 'Winter Launcher'),
          ('winter-island', 'Winter Island'), ('wintertube', 'WinterTube'), ('localmind', 'LocalMind'),
          ('signal', 'Сигнал'), ('windowslauncher', 'Windows Launcher'), ('liquidlauncher', 'Liquid Launcher'),
          ('aerokit', 'AeroKit'), ('phonecasesimulator', 'Phone Case Simulator'), ('winterinstaller', 'WinterInstaller')]

def api(path):
    return json.loads(subprocess.check_output(['gh', 'api', path]))

def snapshot():
    entries = {}
    for repo in REPOS:
        for release in sorted(api(f'repos/{OWNER}/{repo}/releases?per_page=30'), key=lambda r:r.get('published_at') or '', reverse=True):
            tag = release['tag_name']
            if release['draft'] or tag == 'winter-integrations-v2':
                continue
            for asset in release['assets']:
                name = asset['name']
                if name.endswith('.geode') and repo == MONO and re.fullmatch(r'v\d+\.\d+\.\d+',tag):
                    title = name[:-6]
                    key = title
                elif name.endswith(('.apk','.ipa')) and (repo != MONO or tag.startswith(('winter-integrations-', 'winter-installer-'))):
                    title = next((title for prefix,title in TITLES if name.lower().startswith(prefix)), None)
                    if not title or title == "WinterInstaller":
                        continue
                    key = title
                else:
                    continue
                if key in entries or not re.fullmatch(r'sha256:[a-f0-9]{64}',asset.get('digest') or ''):
                    continue
                entries[key]=dict(key=key,title=title,repo=repo,tag=tag,id=asset['id'],file=name,size=asset['size'],sha=asset['digest'][7:],date=release['published_at'])
    return list(entries.values())

def bundle(folder, base):
    assets = json.loads((ASSETS / 'catalog.json').read_text())
    import hashlib
    import shutil
    with ZipFile(base, 'w') as archive:
        for a in sorted(assets,key=lambda item:item['file']):
            if not a['file'].endswith('.geode'):
                continue
            source=folder / a['file']
            data=source.read_bytes()
            if hashlib.sha256(data).hexdigest()!=a['sha']:
                raise ValueError(f"{source.name} differs from GitHub")
            target=ASSETS/'bundled'/source.name
            target.parent.mkdir(exist_ok=True)
            if source.resolve()!=target.resolve():
                shutil.copyfile(source,target)
            archive.writestr(ZipInfo('assets/bundled/'+source.name),data)

if __name__=='__main__':
    import sys
    if len(sys.argv)==3:
        bundle(Path(sys.argv[1]),Path(sys.argv[2]))
    else:
        entries=snapshot()
        (ASSETS/'catalog.json').write_text(json.dumps(entries,ensure_ascii=False,indent=2)+'\n')
        print(len(entries),'verified release assets')
