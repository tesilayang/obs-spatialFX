"""Version closeout: one local, noninteractive batch. Verifies the local upgrade; never publishes."""
import json
import os
import re
import shutil
import subprocess
import sys
import uuid
from datetime import datetime
from pathlib import Path

import workspace_audit as audit
import delivery
from workspace_audit import ROOT, digest, local


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def save(path, data):
    with path.open('x', encoding='utf-8') as out:
        json.dump(data, out, ensure_ascii=False, indent=2)


def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def check(root, version, phase, stage, before=None):
    result = audit.run(root, phase, stage, version, before)
    require(result['status'] == 'PASS', f'{stage} {phase}: {result["errors"]}')
    return result


def pwsh():
    candidates = [Path(os.environ['USERPROFILE']) / '.cache/codex-runtimes/codex-primary-runtime/dependencies/native/powershell/pwsh.exe',
                  Path(os.environ['ProgramFiles']) / 'PowerShell/7/pwsh.exe']
    for path in candidates:
        if path.is_file():
            return path
    raise ValueError('PowerShell 7 missing. No automatic download.')


def scenario(registry, version):
    row = registry[version]
    name = row['finish']
    require(name in ('camera', 'smoke') and row[name] != 'baseline' and re.fullmatch('[a-z0-9_-]+', row[name]),
            'No full integration scenario registered')
    return name, row[name]


def stamp(p):
    stat = p.stat()
    require(p.is_file() and stat.st_nlink == 1, 'Expected one regular file: '+p.name)
    return dict(bytes=stat.st_size, sha256=digest(p))


def artifacts(root, version):
    base = f'OBS_Spatial_FX_V{version}_Setup.'
    results = {}
    for name in ['obs-spatial-fx.dll', 'spatial-qa-driver.dll', base+'exe', base+'pdb', base+'ilk']:
        p = local(root, root/'build'/name)
        if p.exists() or not name.endswith(('.pdb', '.ilk')):
            results[name] = stamp(p)
    return results


def old_build(root, version, task):
    """Only retire exact outputs of a previous successful local run. Never touch old work."""
    actions = []
    groups = {}
    for p in local(root, root/'build').iterdir():
        match = re.fullmatch(r'OBS_Spatial_FX_V(\d+\.\d+\.\d+)_Setup\.(exe|ilk|pdb)', p.name)
        if match and tuple(map(int,match[1].split('.'))) < tuple(map(int,version.split('.'))):
            groups.setdefault(match[1], []).append(local(root,p))
    for prior, paths in groups.items():
        evidence = local(root, root/f'archive/versions/v{prior}/evidence')
        hashes = {p.name:stamp(p) for p in paths}
        proof = None
        if evidence.is_dir():
            for folder in sorted(evidence.iterdir(), reverse=True):
                if not re.fullmatch(r'finish-\d{8}-\d{6}-[a-f0-9]{32}',folder.name):
                    continue
                manifest = local(root,folder/'result.json')
                if not manifest.is_file():
                    continue
                rec = read(manifest)
                if (rec.get('status') == 'PASS' and rec.get('version') == prior and rec.get('batch') == folder.name
                        and all(rec.get('artifacts',{}).get(k) == v for k,v in hashes.items())):
                    proof = manifest
                    break
        if not proof:
            actions.append(dict(version=prior, action='retained: no matching successful manifest', files=hashes))
            continue
        # Prepare and verify every archive copy before removing a single build file.
        destinations = {}
        private = local(root,task/'qa'/('legacy-v'+prior))
        target = local(root,evidence/('retired-'+task.name))
        require(not target.exists(), 'Existing retirement archive')
        for p in paths:
            if p.suffix == '.ilk':
                continue
            copies = []
            for area in [local(root,root/f'releases/archive/v{prior}'),evidence]:
                if area.is_dir():
                    for folder in area.iterdir():
                        if not local(root,folder).is_dir():
                            continue
                        candidate = local(root,folder/p.name)
                        if candidate.is_file() and stamp(candidate) == hashes[p.name]:
                            copies.append(candidate)
            if copies:
                destinations[p.name] = copies[0]
            else:
                if not private.exists():
                    private.mkdir()  # inherit the restricted QA ACL, then rename on the same volume
                with p.open('rb') as src, (private/p.name).open('xb') as dst:
                    shutil.copyfileobj(src, dst)
                destinations[p.name] = target/p.name
        if private.is_dir():
            private.rename(target)
        for name, dest in destinations.items():
            require(stamp(local(root,dest)) == hashes[name], 'Retirement copy changed')
        record = dict(version=prior, action='retired', files=hashes, proof=proof.relative_to(root).as_posix(),
                      retained={k:v.relative_to(root).as_posix() for k,v in destinations.items()})
        save(task/f'retire-v{prior}.json', record)
        for p in paths:
            require(stamp(local(root,p)) == hashes[p.name], 'Old build changed during cleanup')
            p.unlink()
        actions.append(record)
    return actions


def sources(root):
    # Never certify binaries if their source, tests, effects or runner changed in-flight.
    inputs = ['CMakeLists.txt', 'src', 'installer', 'data', 'tests', 'tools/qa_scenarios.json',
              'README.md', 'LICENSE', 'AGENTS.md', 'BUILDING.md', 'DEVELOPMENT_STANDARDS.md',
              'WORKSPACE_CLEANUP_STANDARDS.md', 'docs/v'+audit.version(root), 'tools/delivery.py', 'tools/run_shared_qa.ps1', 'tools/finish.py', 'tools/guard.py', 'tools/workspace_audit.py']
    return audit.inventory(root,[root/path for path in inputs])


def test_count(lines):
    for line in lines:
        summary = re.fullmatch(rb'100% tests passed(?:, 0 tests failed)? out of ([1-9]\d*)',line.strip())
        if summary:
            n = int(summary[1])
            passed = sum(bool(re.search(rb'\bTest\s+#\d+:.*\bPassed\s+',entry)) for entry in lines)
            require(passed == n, 'CTest count mismatch')
            return n
    raise ValueError('No full CTest result')


def supervised(root, task, version, stage):
    log = task/(stage+'.log')
    with log.open('xb') as out:
        subprocess.run([root/'tools'/(stage+'.cmd')], cwd=root, check=True, stdout=out,
                       stderr=subprocess.STDOUT, env=dict(os.environ, PYTHON=sys.executable))
    lines = log.read_bytes().splitlines()
    pre, post = json.loads(lines[0]), json.loads(lines[-1])
    require(post['status'] == post['task'] == 'PASS' and post['compared'] and post['stage'] == stage
            and post['version'] == version and not audit.compare(pre,post), 'Incomplete '+stage+' proof')
    if stage == 'test':
        return test_count(lines)


def exit_health(log, result):
    counts=re.findall(r'Number of memory leaks: (\d+)',log)
    result['exitLeaks']=int(counts[-1]) if counts else None
    require(result['exitLeaks']==0,'Missing or nonzero OBS exit leak count; inspect local log')
    require('[rtmp-services plugin] Successfully updated' not in log,'Unexpected online service update in QA')


def validate_qa(task, version, case, pins, variant):
    qa = task/variant
    module = read(qa/'module.json')
    report = read(qa/'dock-smoke.json')
    pre, post = read(qa/'preflight.json'), read(qa/'postflight.json')
    require(pre['version'] == version and pre['stage'] == 'qa' and pre['protected'] == pins and
            post['status'] == 'PASS' and post['compared'] and not audit.compare(pre,post) and
            (qa/'restore.txt').read_text(encoding='utf-8-sig').startswith('PASS:'), 'QA restore not proven')
    require(module['exit'] == 0 and module['dllHash'].lower() == pins['obs-spatial-fx.dll'] and
            module['exeHash'].lower() == pins['obs-runtime-33.0.1'], 'Wrong module or exit status')
    require(report['scenario'] == case and report['failed'] == 0 and report['checks'] and
            all(c['pass'] is True for c in report['checks']), 'OBS assertions missing or failed')
    return len(report['checks'])


def integrated(root, task, version, mode, case, pins, setup=None):
    variant = "installed" if setup else "qa"
    cmd = [pwsh(), '-NoProfile', '-NonInteractive', '-File', root/'tools/run_shared_qa.ps1',
           '-Version', version, '-Scenario', mode]
    if setup: cmd.append("-Installed")
    plan = json.loads(subprocess.check_output(cmd,cwd=root))
    require(plan['action']=='PREVIEW ONLY' and plan['version']==version and plan['scenario']==case and
            plan['inputs']==pins and re.fullmatch('[A-F0-9]{64}', plan['approvalDigest']), 'QA preview drift')
    ready = dict(batch=task.name, version=version, scenario=mode, digest=plan['approvalDigest'],
                 build=digest(task/'build.log'), test=digest(task/'test.log'))
    if setup: ready.update(setup=setup,devReport=digest(task/'qa/dock-smoke.json'))
    save(task/('installed-ready.json' if setup else 'ready.json'),ready)
    with (task/(variant+'.log')).open('xb') as out:
        subprocess.run(cmd+['-Batch',task.name,'-ExpectedDigest',ready['digest']], cwd=root,check=True,
                       stdout=out,stderr=subprocess.STDOUT)
    return validate_qa(task, version, case, pins, variant)


def pipeline(root, task, version, result):
    mode, case = scenario(read(local(root,root/'tools/qa_scenarios.json')),version)
    snapshot=result['sourceSha256']=sources(root)
    result['stage']='build'
    supervised(root,task,version,'build')
    files=result['artifacts']=artifacts(root,version)
    inputs=check(root,version,'preflight','qa')
    save(task/'qa-before.json', inputs)
    sandbox=local(root,task.parent/'guard-tests')
    created_here=not sandbox.exists()
    result['stage']='test'
    result['tests']=supervised(root,task,version,'test')
    result['stage']='qa'
    try:
        require(files==artifacts(root,version) and sources(root)==snapshot,'Build or source changed after test')
        result['checks']=integrated(root,task,version,mode,case,inputs['protected'])
    finally:
        save(task/'qa-after.json',check(root,version,'postflight','qa',inputs))
    require(files==artifacts(root,version) and sources(root)==snapshot,'Build or source changed after OBS')
    log=(task/'qa/obs.log').read_text(encoding='utf-8-sig',errors='replace')
    exit_health(log,result)
    result['stage']='install'
    before=check(root,version,'preflight','qa')
    save(task/'install-before.json',before)
    try:
        require(inputs['protected']==before['protected'],'Inputs changed before installation')
        setup=delivery.upgrade(root,task,result)
        result['stage']='installed-qa'
        result['installedChecks']=integrated(root,task,version,mode,case,before['protected'],setup)
        health={}
        exit_health((task/'installed/obs.log').read_text(encoding='utf-8-sig',errors='replace'),health)
        result['installedLeaks']=health['exitLeaks']
        require(files==artifacts(root,version) and sources(root)==snapshot,'Inputs changed during installation')
    finally:
        save(task/'install-after.json',check(root,version,'postflight','qa',before))
    proof=delivery.installation_report(root,task,result,setup)
    result['stage']='package'
    before=check(root,version,'preflight','package')
    save(task/'package-before.json',before)
    try:
        result['delivery']=delivery.package(root,task,result,proof)
        require(files==artifacts(root,version) and sources(root)==snapshot,'Inputs changed during packaging')
    finally:
        save(task/'package-after.json',check(root,version,'postflight','package',before))
    result['stage']='cleanup'
    check(root,version,'audit','cleanup')
    before=check(root,version,'preflight','cleanup')
    save(task/'cleanup-before.json',before)
    try:
        if created_here and local(root,sandbox).is_dir() and not any(sandbox.iterdir()):
            sandbox.rmdir()
        result['cleanup']=old_build(root,version,task)
    finally:
        save(task/'cleanup-after.json',check(root,version,'postflight','cleanup',before))
    result.update(stage='complete',status='PASS')


def report(root, task, result):
    v=result['version']
    dest=local(root,root/f'archive/versions/v{v}/evidence'/task.name)
    docs=local(root,root/f'docs/testing/archive/v{v}'/task.name)
    require(not dest.exists() and not docs.exists(), 'Never overwrite an earlier batch')
    before=audit.inventory(task,[task])
    dest.parent.mkdir(parents=True,exist_ok=True)
    task.rename(dest)
    require(audit.inventory(dest,[dest])==before,'Evidence readback failed')
    docs.mkdir(parents=True)
    lines=[f'# Spatial FX v{v} · 本地交付 {result["status"]}', '',f'批次 `{task.name}` · 阶段 `{result["stage"]}`',
           '',f'本批通过的离线测试：{result.get("tests",0)}。本批通过且已复原的 OBS 检查：{result.get("checks",0)}。',
           f"安装验证：{result.get('installedChecks',0)} 项；退出泄漏计数：{result.get('installedLeaks','未核实')}。dist 文件：{len(result.get('delivery',{}))}。对外发布：NOT RUN。",
           f'本地证据：`{dest.relative_to(root).as_posix()}`。私有配置和日志不对外分发。', '',
           '执行：`tools/finish.cmd` → `tools/build.cmd` → `tools/test.cmd` → 开发实机 → 覆盖安装及安装实机 → dist 校验 → 清理及后检。失败即停，未执行的阶段不计通过。','']
    if 'exitLeaks' in result:
        lines.append(f'OBS 退出内存泄漏计数：{result["exitLeaks"]}。仅反映本次退出，不替代长时间直播测试。')
    if 'checks' in result:
        lines.extend(['', '本次已核验实际加载的插件及 OBS 哈希、退出码、原件还原与驱动清除。',
                      '本机截图在证据目录 `qa/` 下；完整逐项检查见 `qa/dock-smoke.json`。'])
    lines.extend(['', '## 本地构建与校验值', ''])
    for name,meta in result.get('artifacts',{}).items():
        lines.append(f'- `build/{name}` SHA256 `{meta["sha256"]}`')
    for item in result.get('cleanup',[]):
        lines.append(f'- v{item["version"]}: {item["action"]} ({len(item["files"])} files)')
    if 'error' in result:
        lines.append('失败阶段及详情见本机 result.json；不得以已完成的早期步骤代替交付。')
    if result['status']=='PASS':
        lines.append(f"本地安装：{result['previousVersion']} → {v}，核对 {len(result['payload'])} 项资源、{result['installedFiles']} 个落盘文件，已验证 ProgramData 下实际模块。见 dist/v{v}/SHA256SUMS.txt。")
        lines.extend(['','共享原件复原及后检 PASS。本批未改变历史 work 指纹，历史迁移另查 cleanup 前后检查。',f'旧版构建文件组：{len(result["cleanup"])}。'])
    with (docs/'TEST_REPORT.md').open('x',encoding='utf-8') as f:
        f.write('\n'.join(lines)+'\n')
    save(dest/'result.json',result)  # publish the manifest last, after successful evidence readback
    print(result['status'],docs/'TEST_REPORT.md',flush=True)


def main():
    root=ROOT
    version=audit.version(root)
    pre=check(root,version,'preflight','develop')
    require(not pre.get('legacy_read_only'), 'Retire completed historical work with cleanup readback before delivery')
    active=local(root,root/f'work/v{version}/active')
    batch='finish-'+datetime.now().strftime('%Y%m%d-%H%M%S-')+uuid.uuid4().hex
    task=local(root,active/batch)
    lock=local(root,active/'finish-lock')
    lock.mkdir(parents=True)  # atomic, no stale lock takeover
    owner=lock/'owner.txt'
    owner.write_text(batch,encoding='ascii')
    task.mkdir()
    print('Evidence:',task,flush=True)
    save(task/'before.json',pre)
    result=dict(batch=batch,version=version,stage='preflight',status='FAIL')
    try:
        pipeline(root,task,version,result)
    except (Exception,KeyboardInterrupt) as exc:
        print('STOP:',result['stage'],str(exc),file=sys.stderr)
        result['error']=str(exc)
    finally:
        post=audit.run(root,'postflight','develop',version,pre)
        save(task/'after.json',post)
        require(post['status']=='PASS' and owner.read_text(encoding='ascii')==batch,
                'Protected state or owner changed. Preserve lock and originals: '+str(post['errors']))
        report(root,task,result)
        owner.unlink()
        lock.rmdir()
    return int(result['status']!='PASS')
