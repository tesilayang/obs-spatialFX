"""Read-only project policy. No downloads, process control, repair, or automatic cleanup."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat

ROOT = Path(__file__).resolve().parents[1]
STAGES = ('develop','build','test','qa','package','release','cleanup')
RUNTIME = Path('shared/runtime/obs33')
EXE = RUNTIME / 'bin/64bit/obs64.exe'
VERSION = r'\d+\.\d+\.\d+'


def version(root):
    found = re.findall(r'(?im)^\s*project\(obs-spatial-fx\s+VERSION\s+('+VERSION+r')\s',
                       local(root,root/'CMakeLists.txt').read_text(encoding='utf-8-sig'))
    if len(found) != 1:
        raise ValueError('VERSION: expected one project version in CMakeLists.txt')
    return found[0]


def reparse(path):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return False
    return stat.S_ISLNK(info.st_mode) or bool(getattr(info,'st_file_attributes',0) & stat.FILE_ATTRIBUTE_REPARSE_POINT)


def local(root, path):
    """Reject traversal and links before reading descendants (including dangling links)."""
    parts = path.relative_to(root).parts
    if '..' in parts or any(':' in part for part in parts):
        raise ValueError(f'PATH: {path}')
    current = root
    for part in parts:
        current /= part
        if reparse(current):
            raise ValueError(f'REPARSE: {current}')
    return path


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream,'sha256').hexdigest()


def verify(path, expected):
    if not re.fullmatch('[0-9a-fA-F]{64}',expected) or digest(path) != expected.lower():
        raise ValueError(f'HASH: {path} differs from the approved manifest; do not overwrite it')


def forbidden(name, area):
    name = name.casefold()
    if name in {'obs64.exe','obs32.exe','obs.exe','obs.dll','obs-frontend-api.dll','portable_mode.txt',
                'obs-plugins','libobs-d3d11.dll','libobs-opengl.dll','cmake.exe','ninja.exe','cl.exe'}:
        return True
    if name.startswith(('qt6','qt5')) and name.endswith('.dll'):
        return True
    return area != 'build' and name in {'spatial-qa-driver.dll','obs-spatial-fx.dll'}


def scan_outputs(root, current, hashes):
    errors = []
    def visit(directory, area):
        for item in directory.iterdir():
            ref = item.relative_to(root)
            if reparse(item):
                errors.append(f'REPARSE: {ref}'); continue
            is_dir = item.is_dir()
            parts = ref.parts[1:]
            if area == 'work':
                if (not re.fullmatch('v'+VERSION,parts[0]) or
                    tuple(map(int,parts[0][1:].split('.'))) > tuple(map(int,current.split('.'))) or
                    (len(parts)>1 and parts[1]!='active') or (len(parts)<=3 and not is_dir)):
                    errors.append(f'LAYOUT: {ref} (expected work/v{current}/active/<task>/)')
            if area == 'dist' and (parts[0]!='v'+current or (len(parts)==1) != is_dir):
                errors.append(f'DIST: {ref} (only files directly in dist/v{current}/)')
            if forbidden(item.name,area):
                errors.append(f'RUNTIME: {ref} (use shared/ directly)')
            if is_dir:
                visit(item,area)
            else:
                info = item.stat()
                if not stat.S_ISREG(info.st_mode):
                    errors.append(f'NOT_FILE: {ref}'); continue
                if info.st_nlink>1:
                    errors.append(f'HARDLINK: {ref}')
                # Size only narrows the search; a duplicate requires identical SHA256.
                if info.st_size in hashes and digest(item) in hashes[info.st_size]:
                    errors.append(f'DUPLICATE: {ref} matches a shared asset')
    for area in ('work','build','dist'):
        base = local(root,root/area)
        if base.exists():
            visit(base,area)
    return errors


def runtime_errors(root, runtime):
    local(root,runtime)
    errors=[]
    override=os.environ.get('OBS_ROOT')
    if override and Path(os.path.abspath(override)) != runtime:
        errors.append(f'OBS_ROOT: expected {runtime}, not {override}')
    if not runtime.is_dir():
        return errors+['RUNTIME: missing shared/runtime/obs33; stop, do not provision a copy']
    for p in runtime.iterdir():
        if p.name.casefold().endswith('qa-originals') or p.name.casefold().startswith('.qa-lock'):
            errors.append(f'RECOVERY: {p}; stop and preserve originals')
    driver=local(root,runtime/'plugins/spatial-qa-driver')
    if driver.exists() and (not driver.is_dir() or any(driver.iterdir())):
        errors.append(f'DRIVER: unexpected files in {driver}')
    for name in ['bin/64bit/spatial-qa-driver.dll','obs-plugins/64bit/spatial-qa-driver.dll']:
        if local(root,runtime/name).exists():
            errors.append('DRIVER: '+name)
    return errors


def inventory(root, directories, relocated=None):
    """A reproducible digest of paths + bytes, never file contents in a report."""
    h=hashlib.sha256()
    def add(p, logical):
        if reparse(p):
            raise ValueError(f'REPARSE: {p}')
        h.update(logical.relative_to(root).as_posix().encode()+b'\0')
        if p.is_dir():
            for child in sorted(p.iterdir()):
                add(child,logical/child.name)
        elif p.is_file():
            h.update(bytes.fromhex(digest(p)))
        else:
            raise ValueError(f'MISSING: {p}')
    for directory in directories:
        add(local(root,(relocated or {}).get(directory,directory)),directory)
    return h.hexdigest()


def assets(root, stage, protected):
    def load(rel):
        return json.loads(local(root,root/rel).read_text(encoding='utf-8-sig'))
    entries=load('shared/assets-manifest.json')['assets']
    deps=load('tools/dependencies.json')['files']
    required={f"shared/toolchain/third_party/{d['file']}":d['sha256'] for d in deps}
    if not required:
        raise ValueError('MANIFEST: missing dependency pins')
    required[EXE.as_posix()]=None
    seen=set(); ids=set(); hashes={}
    for row in entries:
        name=row['path']; ident=row['id']; sha=row['sha256'].lower()
        if (not name.startswith('shared/') or name.casefold() in seen or ident in ids or
            not all(row.get(k) for k in ('id','source','license')) or not re.fullmatch('[0-9a-f]{64}',sha)):
            raise ValueError('MANIFEST: invalid or duplicate asset '+name)
        seen.add(name.casefold());ids.add(ident)
        p=local(root,root/name)
        if name in required:
            pin=required.pop(name)
            if pin and pin.lower()!=sha:
                raise ValueError('MANIFEST: inconsistent dependency pin '+name)
            if name==EXE.as_posix() or stage in ('build','test','qa','package','release'):
                verify(p,sha)
                protected[ident]=sha
        if p.is_file():
            hashes.setdefault(p.stat().st_size,set()).add(sha)
    if required:
        raise ValueError('MANIFEST: missing '+', '.join(required))
    return hashes


def compare(before, after):
    if before.get('phase')!='preflight' or before.get('status')!='PASS' or not before.get('protected'):
        return ['BASELINE: expected a successful preflight report']
    return ['CHANGED: '+key for key in ('stage','version','root','protected') if before.get(key)!=after.get(key)]


def run(root, phase, stage, expected=None, before=None):
    report={'phase':phase,'stage':stage,'root':str(root),'status':'FAIL','protected':{},'errors':[]}
    errors=report['errors']; protected=report['protected']
    try:
        current=report['version']=version(root)
        if expected and expected.removeprefix('v')!=current:
            errors.append(f'VERSION: requested {expected}, active v{current}')
        for name in ['AGENTS.md','BUILDING.md','DEVELOPMENT_STANDARDS.md','WORKSPACE_CLEANUP_STANDARDS.md']:
            text=local(root,root/name).read_text(encoding='utf-8-sig')
            if not text.strip() or (name!='AGENTS.md' and 'v'+current not in text[:120]):
                errors.append(f'VERSION: check {name} against v{current}')
        markers={'src/plugin.cpp':f'module {current} loaded','src/dock.cpp':f'{current} \u00b7 OBS NATIVE',
                 'src/project/project_obs.cpp':f'"plugin_version","{current}"',
                 'installer/setup.rc.in':f'"ProductVersion", "{current}"'}
        for name, marker in markers.items():
            if marker not in local(root,root/name).read_text(encoding='utf-8-sig'):
                errors.append(f'VERSION: {name} does not identify {current}')
        rt=root/RUNTIME
        errors.extend(runtime_errors(root,rt))
        hashes=assets(root,stage,protected)
        errors.extend(scan_outputs(root,current,hashes))
        protected['qa_state']=inventory(root,[rt/'config',rt/'plugins'])
        work=local(root,root/'work')
        old=sorted(d for d in work.iterdir() if d.name!='v'+current) if work.is_dir() else []
        report['legacy_read_only']=[d.name for d in old]
        # A cleanup may relocate a closed legacy tree. Never exempt missing files:
        # only a full readback under the original logical paths can match preflight.
        relocated={}
        if phase=='postflight' and stage=='cleanup' and isinstance(before,dict):
            for name in before.get('legacy_read_only',[]):
                if not re.fullmatch('v'+VERSION,name) or name=='v'+current or work/name in old:
                    continue
                dest=local(root,root/'archive/versions'/name/'evidence/retired-work')
                if dest.is_dir():
                    relocated[work/name]=dest
                    old.append(work/name)
            report['relocated_verified_on_match']=[p.name for p in relocated]
        protected['legacy_work']=inventory(root,sorted(old),relocated)
        if stage in ('build','test','qa','package','release'):
            for file in ['sdk/obs.lib','sdk/obs-frontend-api.lib','third_party/ninja/ninja.exe',
                         'third_party/qt6/bin/Qt6Core.dll','third_party/cmake/cmake-4.4.5-windows-x86_64/bin/cmake.exe',
                         'third_party/cmake/cmake-4.4.5-windows-x86_64/bin/ctest.exe',
                         'third_party/obs-studio-32.0.0/libobs/obs.h']:
                if not local(root,root/'shared/toolchain'/file).is_file():
                    errors.append(f'SDK: shared/toolchain/{file} missing; no auto-install')
        cache_path=local(root,root/'build/CMakeCache.txt')
        if stage in ('test','qa','package','release') or (stage=='build' and (phase=='postflight' or cache_path.exists())):
            cache=cache_path.read_text(encoding='utf-8-sig').splitlines()
            third=root/'shared/toolchain/third_party'
            required={'OBS_ROOT:PATH':rt,'CMAKE_HOME_DIRECTORY:INTERNAL':root,
                      'OBS_SOURCE:PATH':third/'obs-studio-32.0.0',
                      'CMAKE_MAKE_PROGRAM:FILEPATH':third/'ninja/ninja.exe'}
            if stage!='build' or phase=='postflight':
                required['CMAKE_PROJECT_VERSION:STATIC']=current
            if any(line.startswith('Qt6_DIR:') for line in cache):
                required['Qt6_DIR:PATH']=third/'qt6/lib/cmake/Qt6'
            for key,want in required.items():
                if f'{key}={Path(want).as_posix()}' not in cache:
                    errors.append('CACHE: unexpected '+key+'; preserve and inspect build cache')
            if stage in ('test','qa','package','release') and not any(
                    'SPATIAL_PHASE:STRING='+n in cache for n in ('4','5')):
                errors.append('CACHE: full verification requires tools/build.cmd (phase 4 or 5)')
        if stage=='qa':
            for file in ['obs-spatial-fx.dll','spatial-qa-driver.dll']:
                protected[file]=digest(local(root,root/'build'/file))
            protected['effects']=inventory(root,[root/'data/effects'])
        if stage in ('package','release'):
            # No approval by inference from a development run or an older release.
            approved=local(root,root/f'docs/testing/archive/v{current}/installed33/verification.json')
            if not approved.is_file():
                errors.append('INSTALLED: missing installed-payload verification '+str(approved))
            else:
                data=json.loads(approved.read_text(encoding='utf-8-sig'))
                if data.get('status')!='PASS' or data.get('version')!=current or not data.get('checks') or not all(c.get('pass') is True for c in data['checks']):
                    errors.append('INSTALLED: incomplete, wrong version or failed checks')
                for file,key in [('obs-spatial-fx.dll','dllSha256'),(f'OBS_Spatial_FX_V{current}_Setup.exe','installerSha256')]:
                    verify(local(root,root/'build'/file),data[key])
        if phase=='postflight':
            if not isinstance(before,dict):
                errors.append('BASELINE: postflight requires a preflight report')
            else:
                errors.extend(compare(before,report))
    except (OSError,ValueError,KeyError,TypeError,AttributeError) as exc:
        errors.append(str(exc))
    report['status']='FAIL' if errors else 'PASS'
    return report


def main(phase='audit'):
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stage',choices=STAGES,default='develop')
    parser.add_argument('--version')
    parser.add_argument('--json',action='store_true')
    if phase=='postflight':
        parser.add_argument('--before',type=Path,required=True)
    args=parser.parse_args()
    try:
        before=json.loads(args.before.read_text(encoding='utf-8-sig')) if getattr(args,'before',None) else None
        if getattr(args,'before',None) and not isinstance(before,dict):
            raise ValueError('BASELINE: invalid report')
    except (ValueError,OSError) as exc:
        parser.error(str(exc))
    result=run(ROOT,phase,args.stage,args.version,before)
    result['compared']=before is not None
    if args.json:
        print(json.dumps(result,ensure_ascii=True,sort_keys=True))
    else:
        print(f"{result['status']} {phase} {args.stage} v{result.get('version','?')} | read-only | baseline compared: {before is not None}")
        for error in result['errors']:
            print(' -',error)
        if result['errors']:
            print('STOP: preserve files. See AGENTS.md. No automatic repair or fallback.')
    return int(bool(result['errors']))


if __name__=='__main__':
    raise SystemExit(main())
