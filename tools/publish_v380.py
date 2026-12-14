"""Package v3.8.0 from its committed source and installed-payload verification."""
import argparse
import hashlib
import json
import re
import shutil
import subprocess
import zipfile
from pathlib import Path
if __name__ == '__main__':
    raise SystemExit('BLOCKED: historical entry point. See BUILDING.md for current delivery gates.')

from package_v370 import digest, read, resources

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / 'work/v3.8.0/publication'
BASE = ROOT / 'dist/v3.8.0-particle-drift'
PROOF = ROOT / 'work/v3.8.0/particle-drift'
DIST = ROOT / 'dist/v3.8.0-release'


def git(*args):
    return subprocess.check_output(['git', *args], cwd=ROOT)


def dump(path, value):
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2)+'\n', encoding='utf-8')


def main(commit):
    commit = git('rev-parse', commit).decode().strip()
    setup = ROOT / 'build/OBS_Spatial_FX_V3.8.0_Setup.exe'
    assert digest(BASE/setup.name) == '512D519E090B0C39F5519E449CC3130242202635D54327397B320A7A25D13618'
    payload = resources(setup)
    dll = next(p['sha256'] for p in payload if p['id'] == 101)
    assert len(payload) == 24 and digest(ROOT/'build/obs-spatial-fx.dll') == dll
    for folder in ('final-bridge', 'reopened-bridge'):
        loaded = read(PROOF/folder/'installed-path.json')
        assert loaded['InstalledHash'] == dll
        assert loaded['LoadedModules'] and all(m['Sha256'] == dll for m in loaded['LoadedModules'])
        for shader in loaded['ShaderAssets']:
            assert digest(ROOT/'data/effects'/shader['Name']) == shader['Sha256']
        assert read(PROOF/folder/'exit-status.json')['normal']
        log = (PROOF/folder/'obs-runtime.log').read_text(encoding='utf-8-sig')
        assert 'module 3.8.0 loaded, OBS=33.0.1' in log
        assert 'Number of memory leaks: 0' in log
        assert not re.search(r'Not all shader parameters|Error compiling|effect compilation failed', log)
    checks = {}
    for group in ('after-final', 'controls-final', 'optics-final', 'perf-final', 'restart-final'):
        rows = read(PROOF/group/'checks.json')
        assert rows and all(c['status'] == 'PASS' for c in rows)
        checks[group] = len(rows)
    assert read(PROOF/'cleanup.json')['status'] == 'PASS'
    assert '100% tests passed out of 3' in (WORK/'tests.log').read_text(encoding='utf-8-sig')
    assert 'Linking CXX executable OBS_Spatial_FX_V3.8.0_Setup.exe' in (WORK/'build.log').read_text(encoding='utf-8-sig')
    installed = read(WORK/'install.json')
    loaded = read(WORK/'bridge/installed-path.json')
    assert installed['exitCode'] == 0 and installed['installed'] == loaded['InstalledHash'] == dll
    assert loaded['LoadedModules'] and all(m['Sha256'] == dll for m in loaded['LoadedModules'])
    assert read(WORK/'bridge/exit-status.json')['normal']
    assert read(WORK/'cleanup.json')['status'] == 'PASS'
    smoke = read(WORK/'smoke/checks.json')
    assert len(smoke) >= 9 and all(c['status'] == 'PASS' for c in smoke)

    tree = {}
    for row in git('ls-tree', '-r', '-z', commit).split(b'\0'):
        if not row:
            continue
        metadata, name = row.split(b'\t', 1)
        tree[name.decode('utf-8')] = metadata.split()[2].decode()
    files = sorted(tree)
    def matches(name, data):
        return hashlib.sha1(b'blob '+str(len(data)).encode()+b'\0'+data).hexdigest() == tree[name]
    source_files = {}
    with zipfile.ZipFile(BASE/'OBS_Spatial_FX_V3.8.0_Source.zip') as tested:
        tested_names = set(tested.namelist())
        compiled = [n for n in files if n.startswith(('src/', 'data/', 'installer/', 'cmake/')) or n == 'CMakeLists.txt']
        for name in compiled:
            assert name in tested_names and matches(name, tested.read(name)), 'Compiled source changed: '+name
        for name in tested_names:
            if name.startswith(('src/', 'data/', 'installer/', 'cmake/')) or name == 'CMakeLists.txt':
                assert name in files, 'Compiled source omitted: '+name
    for name in files:
        if name.startswith(('src/', 'data/', 'tests/', 'tools/', 'installer/', 'cmake/', 'docs/v3.8.0/')) or name in ('README.md', 'BUILDING.md', 'CMakeLists.txt', 'DEVELOPMENT_STANDARDS.md'):
            assert matches(name, (ROOT/name).read_bytes()), 'Working source differs: '+name
    assert 'v3.8.0' in git('show', commit+':README.md').decode('utf-8')
    assert not DIST.exists(), 'Preserve previous delivery'
    DIST.mkdir()
    shutil.copy2(setup, DIST/setup.name)
    source = DIST/'OBS_Spatial_FX_V3.8.0_Source.zip'
    subprocess.run(['git', 'archive', '--format=zip', '-o', str(source), commit], cwd=ROOT, check=True)
    with zipfile.ZipFile(source) as archived:
        assert archived.testzip() is None
        assert {n for n in archived.namelist() if not n.endswith('/')} == set(files)
        for name in files:
            data = archived.read(name)
            assert matches(name, data), name
            source_files[name] = dict(bytes=len(data), sha256=hashlib.sha256(data).hexdigest().upper())
    dump(DIST/'RELEASE_MANIFEST.json', dict(
        version='3.8.0', tag='v3.8.0', commit=commit,
        installer=dict(name=setup.name, bytes=setup.stat().st_size, sha256=digest(setup)),
        source=dict(name=source.name, bytes=source.stat().st_size, sha256=digest(source)),
        dllSha256=dll, resources=payload, sourceFiles=source_files))
    (DIST/'SHA256SUMS.txt').write_text(''.join(digest(p)+'  '+p.name+'\n' for p in sorted(DIST.iterdir())), encoding='utf-8')
    WORK.mkdir(exist_ok=True, parents=True)
    dump(WORK/'verification.json', dict(status='PASS', commit=commit, sourceFiles=len(files),
        compiledFilesCompared=len(compiled), installedDll=dll, checks=checks,
        assets=[dict(name=p.name, bytes=p.stat().st_size, sha256=digest(p)) for p in sorted(DIST.iterdir())]))
    print((WORK/'verification.json').read_text(encoding='utf-8'))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('commit')
    main(parser.parse_args().commit)
