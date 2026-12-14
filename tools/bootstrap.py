"""Offline by default. Provisioning is an explicitly approved maintenance task only."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import urllib.request
import zipfile

sys.dont_write_bytecode = True
from workspace_audit import ROOT, local, verify


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--verify-only', action='store_true', help='default; no writes or network')
    mode.add_argument('--provision', action='store_true', help='operator only; missing inputs only')
    provision = parser.parse_args().provision
    manifest = json.loads(local(ROOT, ROOT/'tools/dependencies.json').read_text(encoding='utf-8'))
    third = local(ROOT, ROOT/'shared/toolchain/third_party')
    template = local(ROOT, third/'obs-plugintemplate')
    if provision:
        if not sys.stdin.isatty():
            raise SystemExit('BLOCKED: interactive operator required')
        print(third, json.dumps(manifest, indent=2), 'Template: https://github.com/obsproject/obs-plugintemplate.git')
        if input('Operator only: type PROVISION MISSING to download/extract missing inputs: ') != 'PROVISION MISSING':
            raise SystemExit('Cancelled')
        third.mkdir(parents=True, exist_ok=True)
    for entry in manifest['files']:
        archive = local(third, third/entry['file'])
        if not archive.exists():
            if not provision:
                raise SystemExit('Missing '+str(archive))
            request = urllib.request.Request(entry['url'],headers={'User-Agent':'OBS-Spatial-FX-build','Accept':'application/octet-stream'})
            partial = local(third, archive.with_suffix('.partial'))
            with partial.open('xb') as out, urllib.request.urlopen(request,timeout=120) as response:
                while block := response.read(1024*1024):
                    out.write(block)
            verify(partial, entry['sha256'])
            partial.rename(archive)
        verify(archive, entry['sha256'])
        print('PASS SHA256', entry['name'], entry['sha256'], flush=True)
        if not provision:
            continue
        folder = local(third, third/entry['folder'])
        if entry['archive']=='zip':
            if not folder.exists():
                folder.mkdir()
                with zipfile.ZipFile(archive) as z:
                    z.extractall(folder)
        else:
            expected = entry['name'].replace('obs-', 'obs-studio-')
            if not local(third, third/expected).exists():
                with tarfile.open(archive) as t:
                    if any(Path(member.name).parts[:1] != (expected,) for member in t):
                        raise SystemExit('Unexpected OBS source archive layout')
                    t.extractall(folder, filter='data')
    if not template.exists():
        if not provision:
            raise SystemExit('Missing '+str(template))
        subprocess.run(['git','clone','https://github.com/obsproject/obs-plugintemplate.git',str(template)],check=True)
        subprocess.run(['git','-C',str(template),'checkout',manifest['templateCommit']],check=True)
    # This shared checkout can be owned by a different local build account.
    # Only this read-only query gets the exact path, never a global or wildcard exception.
    local(third, template/'.git')
    actual = subprocess.check_output(['git', '-c', 'safe.directory='+template.as_posix(),
                                      '-C', str(template), 'rev-parse', 'HEAD'], text=True).strip()
    if actual != manifest['templateCommit']:
        raise SystemExit('Template revision mismatch')
    print('PASS official template commit',actual)


if __name__ == '__main__':
    main()
