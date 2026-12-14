"""Local delivery only. Invoked by finish after development QA; never publish."""
import ctypes as c
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import winreg
import zipfile
from workspace_audit import local, digest, verify

DLL = 'obs-spatial-fx.dll'
BASE = Path(r'C:\ProgramData\obs-studio\plugins\obs-spatial-fx')
INSTALLED = BASE/'portable33/obs-spatial-fx'
KEY = r'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\OBS Spatial FX'


def require(ok, message):
    if not ok:
        raise ValueError(message)


def regular(path):
    local(Path(path.anchor),path)
    require(path.is_file() and path.stat().st_nlink==1, 'Expected ordinary file: '+str(path))
    return path


def payload(root, exe):
    """Read PE as data. Enumerate all RCDATA, not just the DLL resource."""
    k=c.WinDLL('kernel32',use_last_error=True)
    ptr=c.c_void_p
    enum_cb=c.WINFUNCTYPE(c.c_int,ptr,ptr,ptr,c.c_ssize_t)
    def api(name,ret,*args):
        f=getattr(k,name); f.argtypes=args; f.restype=ret
        return f
    load=api('LoadLibraryExW',ptr,c.c_wchar_p,ptr,c.c_uint)
    free=api('FreeLibrary',c.c_int,ptr)
    enum=api('EnumResourceNamesW',c.c_int,ptr,ptr,enum_cb,c.c_ssize_t)
    find=api('FindResourceW',ptr,ptr,ptr,ptr)
    size=api('SizeofResource',c.c_uint,ptr,ptr)
    fetch=api('LoadResource',ptr,ptr,ptr)
    lock=api('LockResource',ptr,ptr)
    rows=re.findall(r'(?m)^(\d+) RCDATA "([^"]+)"',regular(root/'build/generated/setup.rc').read_text(encoding='utf-8-sig'))
    paths={int(i):Path(name) for i,name in rows}
    allowed={101:root/'build'/DLL,102:root/'data/effects/spatial.effect',103:root/'README.md',104:root/'LICENSE',105:root/'data/PROJECT_NOTICES.txt'}
    fx=[p for p in (root/'data/effects').iterdir() if p.name!='spatial.effect']
    require(len(rows)==len(paths) and all(paths.get(i)==p for i,p in allowed.items()) and
            set(paths)==set(allowed)|set(range(201,201+len(fx))) and
            {p for i,p in paths.items() if i>=201}==set(fx) and
            all(p.suffix=='.body' or p.name=='AA_NOTICES.txt' for p in fx),'Unexpected installation payload')
    h=load(str(regular(exe)),None,2)
    require(h,'Cannot read candidate resources')
    result={}
    try:
        ids=[]
        cb=enum_cb(lambda _a,_b,i,_d: ids.append(i) or 1)
        require(enum(h,10,cb,0) and set(ids)==set(paths),'Unexpected RCDATA')
        for i,p in paths.items():
            data=regular(p).read_bytes()
            r=find(h,i,10)
            require(r and size(h,r)==len(data)>0,'Missing/wrong size: '+p.name)
            address=lock(fetch(h,r))
            require(address and c.string_at(address,len(data))==data,'Resource mismatch: '+p.name)
            result[p.name]=hashlib.sha256(data).hexdigest()
    finally:
        free(h)
    return result


def registered():
    with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,KEY,0,winreg.KEY_READ|winreg.KEY_WOW64_64KEY) as k:
        require(Path(winreg.QueryValueEx(k,'InstallLocation')[0])==BASE,'Wrong plugin destination')
        version=winreg.QueryValueEx(k,'DisplayVersion')[0]
    line=regular(BASE/'install-manifest.txt').read_text(encoding='utf-8-sig').splitlines()[0]
    require(line=='OBS Spatial FX '+version and re.fullmatch(r'\d+\.\d+\.\d+',version),'Local installation is inconsistent')
    return version


def installation_files(hashes, setup):
    result={BASE/'Uninstall.exe':setup}
    for name,sha in hashes.items():
        if name==DLL:
            areas=[BASE,BASE/'bin/64bit',INSTALLED]
        elif name in ('README.md','LICENSE','PROJECT_NOTICES.txt'):
            areas=[BASE]
        else:
            areas=[BASE/'data/effects',INSTALLED/'data/effects',BASE/'portable-data/obs-spatial-fx/effects']
        for area in areas:
            result[area/name]=sha
    return result


def verify_install(v, hashes, setup):
    require(registered()==v,'Installed version mismatch')
    files=installation_files(hashes,setup)
    for p,sha in files.items():
        verify(regular(p),sha)
    return len(files)


def upgrade(root,task,result):
    v=result['version']; exe=root/'build'/f'OBS_Spatial_FX_V{v}_Setup.exe'
    sha=result['artifacts'][exe.name]['sha256']
    verify(regular(exe),sha)
    hashes=payload(root,exe)
    require(hashes[DLL]==result['artifacts'][DLL]['sha256'],'Wrong embedded DLL')
    result['payload']=hashes
    prior=result['previousVersion']=registered()
    require(tuple(map(int,prior.split('.')))<=tuple(map(int,v.split('.'))),'Refusing downgrade')
    previous=digest(regular(BASE/'Uninstall.exe'))
    for p in installation_files(hashes,sha):
        local(Path(p.anchor),p)
        if p.exists(): regular(p)
    result['installAction']='upgrade' if previous!=sha else 'verify-existing'
    if previous!=sha:
        # The installed uninstaller is a byte-for-byte copy of the previous setup.
        oldname=f'OBS_Spatial_FX_V{prior}_Setup.exe'
        locations=[root/f'releases/archive/v{prior}',root/f'archive/versions/v{prior}/evidence']
        rollback=next((p for area in locations if local(root,area).is_dir() for p in area.glob('*/'+oldname)
                       if digest(regular(p))==previous),None)
        if not rollback:
            rollback=task/'qa'/oldname
            with (BASE/'Uninstall.exe').open('rb') as src,rollback.open('xb') as dst:
                shutil.copyfileobj(src,dst)
        verify(rollback,previous)
        result['rollbackSetupSha256']=previous
        result['rollbackSetup']=rollback.relative_to(task if task in rollback.parents else root).as_posix()
        verify(exe,sha)
        require(registered()==prior and digest(BASE/'Uninstall.exe')==previous,'Installation changed')
        print('Upgrading local Spatial FX',prior,'->',v,'using the verified installer',flush=True)
        log=task/'qa/install.log'
        proc=subprocess.run([exe,'/SILENT','/OBSROOT='+str(root/'shared/runtime/obs33'),'/LOG='+str(log)],cwd=root)
        result['installerExit']=proc.returncode
        require(proc.returncode==0 and 'PASS installed to' in log.read_text(encoding='utf-8-sig',errors='replace'),
                f'Installer exit {proc.returncode}; inspect installation log. No retry.')
    result['installedFiles']=verify_install(v,hashes,sha)
    return sha


def installation_report(root,task,result,setup):
    v=result['version'];qa=task/'installed'
    module=json.loads((qa/'module.json').read_text(encoding='utf-8-sig'))
    require(Path(module['module'])==INSTALLED/DLL and module['dllHash'].lower()==result['payload'][DLL], 'Wrong installed module')
    log=(qa/'obs.log').read_text(encoding='utf-8-sig',errors='replace')
    require(f'[SpatialFX] module {v} loaded, OBS=33.0.1' in log and not re.search(r'Not all shader parameters|effect compilation failed|\[SpatialFX\].*(?:failed|failure)',log,re.I),'Installed OBS runtime error')
    checks=json.loads((qa/'dock-smoke.json').read_text(encoding='utf-8-sig'))['checks']
    require(len(checks)==result['checks']==result['installedChecks'] and result['installedLeaks']==0 and
            checks==json.loads((task/'qa/dock-smoke.json').read_text(encoding='utf-8-sig'))['checks'],'Installed checks differ from development')
    verify_install(v,result['payload'],setup)
    data=dict(version=v,batch=task.name,status='PASS',dllSha256=result['payload'][DLL],installerSha256=setup,
              checks=checks,exitLeaks=0,installedFiles=result['installedFiles'],payload=result['payload'],module='portable33/obs-spatial-fx/'+DLL)
    folder=local(root,root/f'docs/testing/archive/v{v}/installed33');folder.mkdir(parents=True,exist_ok=True)
    path=local(root,folder/'verification.json')
    if path.exists():
        regular(path);shutil.copyfile(path,task/'previous-verification.json')
    temp=local(root,task/'verification.json')
    with temp.open('x',encoding='utf-8') as out: json.dump(data,out,indent=2,ensure_ascii=False)
    temp.replace(path)
    return data


def archive(path,items):
    with zipfile.ZipFile(path,'x',zipfile.ZIP_DEFLATED) as z:
        for name,p in sorted(items.items()):
            z.write(regular(p),name)
    with zipfile.ZipFile(path) as z:
        require(set(z.namelist())==set(items) and not z.testzip(),'Archive readback failed')
        for name,p in items.items():
            require(hashlib.sha256(z.read(name)).hexdigest()==digest(p),'ZIP entry changed: '+name)


def source_files(root,v):
    files=subprocess.check_output(['git','ls-files','--cached','--others','--exclude-standard','-z'],cwd=root).decode('utf8').split('\0')
    fixed={'CMakeLists.txt','LICENSE','README.md','AGENTS.md','CLAUDE.md','GEMINI.md','BUILDING.md','WORKSPACE_CLEANUP_STANDARDS.md','DEVELOPMENT_STANDARDS.md','.gitignore','shared/assets-manifest.json'}
    prefixes=('src/','data/','installer/','tools/','tests/',f'docs/v{v}/','docs/architecture/','.github/')
    return {name:root/name for name in set(files)|fixed if (name in fixed or name.startswith(prefixes)) and (root/name).is_file()}


def package(root,task,result,proof):
    v=result['version'];prefix=f'OBS_Spatial_FX_V{v}_';name=prefix+'Setup.exe'
    dest=local(root,root/f'dist/v{v}')
    stage=local(root,task/'candidate');stage.mkdir()
    shutil.copyfile(root/'build'/name,stage/name);verify(stage/name,proof['installerSha256'])
    files=source_files(root,v)
    for area in ('src','installer','data'):
        require(all(p.relative_to(root).as_posix() in files for p in (root/area).rglob('*') if p.is_file()),'Missing product source')
    archive(stage/(prefix+'Source.zip'),files)
    evidence={n:task/'installed'/n for n in ['dock-smoke.json','camera-track.png','sections.png','layer-editor.png','card-settings.png',*[f'dock-tab-{i}.png' for i in range(5)]]}
    evidence['verification.json']=root/f'docs/testing/archive/v{v}/installed33/verification.json'
    archive(stage/(prefix+'Evidence.zip'),evidence)
    shutil.copyfile(root/f'docs/v{v}/USER_GUIDE.md',stage/(prefix+'Guide.md'))
    (stage/'PAYLOAD_MANIFEST.json').write_text(json.dumps(proof,indent=2,ensure_ascii=False),encoding='utf-8')
    (stage/'CHANGELOG.md').write_text(f'''# OBS Spatial FX v{v} · 更新说明

- 共面图层按时间轴排序，勾选导入、Delete 确认和撤销。
- 时间轴循环直接显示主摄像机关键帧，撤销和重做移至播放控制下方。标题栏切换机位卡片，原片段编排从「更多」打开。
- 机位卡设置可展开，编辑时同步预览主舞台。支持拖动排序、定时与 BPM 轮换、统一过渡。
- 灯光分步引导，空间装配和插片保留在进阶设置。

`tools/finish.cmd`：离线 {result['tests']}；OBS 33.0.1 开发与安装实机各 {result['checks']} 项通过，退出泄漏计数均为 0。截图与断言见 Evidence.zip。未做长时间直播测试。
''',encoding='utf-8')
    sums={p.name:digest(p) for p in sorted(stage.iterdir())}
    (stage/'SHA256SUMS.txt').write_text(''.join(f'{h}  {n}\n' for n,h in sums.items()),encoding='ascii')
    sums['SHA256SUMS.txt']=digest(stage/'SHA256SUMS.txt')
    if dest.exists():
        # Only retire a known, unchanged candidate. Keep it recoverable until readback.
        if any(dest.iterdir()):
            old={p.name:digest(regular(p)) for p in dest.iterdir()}
            require(set(old)==set(sums),'Unknown dist files; preserve')
            batch=json.loads((dest/'PAYLOAD_MANIFEST.json').read_text(encoding='utf-8'))['batch']
            require(re.fullmatch('finish-\\d{8}-\\d{6}-[a-f0-9]{32}',batch),'Unknown candidate')
            rec=json.loads(local(root,root/f'archive/versions/v{v}/evidence/{batch}/result.json').read_text())
            require(rec.get('status')=='PASS' and rec.get('delivery')==old,'Prior candidate changed')
            dest.rename(task/'previous-candidate')
        else:
            dest.rmdir()
    dest.parent.mkdir(exist_ok=True)
    try:
        stage.rename(dest)
        for n,h in sums.items(): verify(regular(dest/n),h)
        # Record references rather than duplicating an unchanged setup and guide.
        previous=local(root,task/'previous-candidate')
        if previous.exists():
            same={n:h for n,h in old.items() if sums[n]==h}
            if same:
                with (task/'previous-identical.json').open('x') as f: json.dump(same,f,indent=2)
            for n,h in same.items():
                verify(regular(dest/n),h)
                verify(regular(previous/n),h)
                (previous/n).unlink()
    except Exception:
        if not dest.exists() and (task/'previous-candidate').exists(): (task/'previous-candidate').rename(dest)
        raise
    return sums
