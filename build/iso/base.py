"""Recreate the checksum-pinned WinterOS release input on the Actions runner."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import zipfile


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def main():
    kit = Path(sys.argv[1])
    catalog = Path(__file__).resolve().parents[1] / 'publish/files.json'
    expected = next(item for item in json.loads(catalog.read_text()) if item['name'] == kit.name)
    if sha(kit) != expected['sha256']:
        raise SystemExit('The original download kit differs from the 0.1.3 release.')
    with zipfile.ZipFile(kit) as archive:
        manifest = json.loads(archive.read('manifest.json'))
    # Many mirrors ignore byte ranges. Download the original upstream ISO once;
    # the release kit validates its individual extents and its final assembled ISO.
    base = Path('cachyos-261122.iso')
    project_path = manifest['base'].split('/project/', 1)[1]
    mirrors = [
        manifest['base'],
        'https://downloads.sourceforge.net/project/' + project_path,
    ]
    for mirror in mirrors:
        proc = subprocess.run(['curl', '--fail', '--location', '--retry', '2',
                               '--silent', '--show-error', '--output', str(base), mirror])
        if proc.returncode == 0 and base.stat().st_size == manifest['base_size']:
            break
    else:
        raise SystemExit('Could not download the full pinned 261122 upstream image.')
    # The kit resumes already-verified extents on retry.
    for attempt in range(2):
        result = subprocess.run([sys.executable, str(kit), '--stock-iso', str(base)])
        if result.returncode == 0:
            break
    else:
        raise SystemExit('Could not reconstruct the original WinterOS 0.1.3 release.')
    base.unlink()
    if sha(Path(manifest['name'])) != manifest['sha256']:
        raise SystemExit('Reconstructed ISO digest mismatch.')


if __name__ == '__main__':
    main()
