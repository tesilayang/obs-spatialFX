"""Build a local candidate from the tested Windows installer and UI evidence."""
import shutil
import subprocess
from tempfile import TemporaryDirectory
from pathlib import Path
if __name__ == '__main__':
    raise SystemExit('BLOCKED: historical entry point. See BUILDING.md for current delivery gates.')

from package_v370 import resources
from package_v380 import archive, read, require, sha, write

root = Path(__file__).resolve().parents[1]
evidence = root / 'archive/versions/v3.8.1/evidence/dock-fit'
destination = root / 'dist/v3.8.1'
report = root / 'docs/testing/archive/v3.8.1/dock-fit/TEST_REPORT.md'


def package(out):
    setup = root / 'build/OBS_Spatial_FX_V3.8.1_Setup.exe'
    dll = sha(root / 'build/obs-spatial-fx.dll')
    embedded = resources(setup)
    require(len(embedded) == 24 and any(x['id'] == 101 and x['sha256'] == dll for x in embedded), 'Wrong payload')
    installed = read(evidence / 'verified/installed-path.json')
    require(installed['InstalledHash'] == dll and installed['LoadedModules'] and
            all(x['Sha256'] == dll for x in installed['LoadedModules']), 'Loaded DLL mismatch')
    smoke = read(evidence / 'verified/dock-smoke.json')
    require(smoke['scenario'] == 'v381' and len(smoke['checks']) >= 33 and all(c['pass'] for c in smoke['checks']), 'OBS QA failed')
    require('module 3.8.1 loaded, OBS=33.0.1' in (evidence / 'verified/obs-runtime.log').read_text(encoding='utf-8-sig'), 'Runtime mismatch')
    require('100% tests passed out of 7' in (evidence / 'tests-final.log').read_text(encoding='utf-8-sig'), 'CTest failed')
    cleanup = read(evidence / 'cleanup-verified.json')
    require(cleanup['configRestored'] and cleanup['qaRemoved'], 'QA cleanup incomplete')
    require(all(h in report.read_text(encoding='utf-8') for h in (dll, sha(setup))), 'Report hash mismatch')
    paths = subprocess.check_output(['git','ls-files','--cached','--others','--exclude-standard','-z', '--',
        'src','data','installer','tools','tests','cmake','docs/architecture','docs/v3.8.1','docs/testing/archive/v3.8.1',
        'docs/release/archive/v3.8.1','docs/v3.4.1/ALGORITHM_PROVENANCE.md','CMakeLists.txt','README.md','BUILDING.md',
        'LICENSE','AGENTS.md','DEVELOPMENT_STANDARDS.md','WORKSPACE_CLEANUP_STANDARDS.md','.gitignore'],cwd=root).decode().split('\0')
    source = [(n,root/n) for n in set(paths) if n and (root/n).is_file()]
    require(all(p.suffix.lower() not in {'.exe','.dll','.obj','.lib','.pdb','.pem','.key','.pyc'} for _,p in source),'Unexpected file')
    require({'src/editor.cpp','tools/package_v381.py','tests/obs_qa_driver.cpp','CMakeLists.txt'} <= {n for n,_ in source},'Source missing')
    shutil.copy2(setup,out/setup.name)
    archive(out/'OBS_Spatial_FX_V3.8.1_Source.zip',source)
    write(out/'PAYLOAD_MANIFEST.json',dict(version='3.8.1',dll=dll,installer=sha(setup),resources=embedded,report=sha(report),sourceFiles=len(source)))
    results = [(p.relative_to(evidence).as_posix(),p) for p in evidence.rglob('*') if p.is_file()]
    archive(out/'OBS_Spatial_FX_V3.8.1_Evidence.zip',results+[(report.name,report),('PAYLOAD_MANIFEST.json',out/'PAYLOAD_MANIFEST.json')])
    sums = ''.join(f'{sha(p)}  {p.name}\n' for p in sorted(out.iterdir()))
    (out/'SHA256SUMS.txt').write_text(sums,encoding='utf-8')
    return sums


if __name__ == '__main__':
    work = root / 'work/v3.8.1/active/dock-fit'
    work.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=work) as temp:
        candidate = Path(temp)
        sums = package(candidate)
        destination.mkdir(parents=True, exist_ok=True)
        for item in sorted(candidate.iterdir(), key=lambda p: p.name == 'SHA256SUMS.txt'):
            item.replace(destination / item.name)
        for line in sums.splitlines():
            digest, name = line.split('  ', 1)
            require(sha(destination / name) == digest, 'Delivery hash mismatch: ' + name)
        print(sums)
