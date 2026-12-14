"""Single Windows entry point for read-only checks and supervised local build/test."""
import argparse
import json
import os
import subprocess
import sys
from workspace_audit import ROOT, RUNTIME, run, main as audit


def execute(stage, phase):
    third = ROOT/'shared/toolchain/third_party'
    cmake = third/'cmake/cmake-4.4.5-windows-x86_64/bin'
    runtime = ROOT/RUNTIME
    env = dict(os.environ, OBS_ROOT=str(runtime), PYTHON=sys.executable)
    # Import the supported local VS environment only after a successful preflight.
    setup = ROOT/'shared/toolchain/msvc/setup_x64.bat'
    if setup.is_file():
        output = subprocess.check_output(['cmd.exe','/d','/u','/c',
            r'call shared\toolchain\msvc\setup_x64.bat >nul && set'],cwd=ROOT,env=env).decode('utf-16le')
        for line in output.splitlines():
            name,_,value=line.partition('=')
            if name:
                env[name.upper()]=value
    env['PATH']=os.pathsep.join(map(str,[cmake,third/'ninja',runtime/'bin/64bit',env['PATH']]))

    def invoke(*args):
        subprocess.run(args,check=True,cwd=ROOT,env=env)
    if stage=='test':
        invoke(cmake/'ctest.exe','--test-dir','build','--output-on-failure','--no-tests=error')
    else:
        invoke(cmake/'cmake.exe','-S','.','-B','build','-G','Ninja','-DCMAKE_BUILD_TYPE=RelWithDebInfo',
               f'-DSPATIAL_PHASE={phase}', f'-DCMAKE_MAKE_PROGRAM={third}/ninja/ninja.exe',
               f'-DOBS_ROOT={runtime}', f'-DOBS_SOURCE={third}/obs-studio-32.0.0',
               f'-DCMAKE_PREFIX_PATH={third}/qt6', f'-DSPATIAL_PYTHON={sys.executable}')
        invoke(cmake/'cmake.exe','--build','build','--parallel','6')


def supervised(stage, phase, task=execute):
    before=run(ROOT,'preflight',stage)
    print(json.dumps(before,sort_keys=True),flush=True)
    if before['errors']:
        return 1
    code=1
    try:
        task(stage,phase)
        code=0
    except (subprocess.CalledProcessError,OSError,KeyboardInterrupt) as exc:
        print(f'FAIL {stage}: {exc}',file=sys.stderr)
    finally:
        after=run(ROOT,'postflight',stage,before=before)
        after['check_status']=after['status']
        after['task']='FAIL' if code else 'PASS'
        if code:
            after['status']='FAIL'
        after['compared']=True
        print(json.dumps(after,sort_keys=True),flush=True)
    return code or int(bool(after['errors']))


if __name__=='__main__':
    if sys.argv[1:]==['finish']:
        from finish import main
        sys.exit(main())
    if len(sys.argv)>1 and sys.argv[1] in ('preflight','postflight','audit'):
        sys.exit(audit(sys.argv.pop(1)))
    parser=argparse.ArgumentParser(usage='guard.cmd {preflight|audit|postflight} [--stage STAGE] [--json] | build [0-5] | test | finish')
    parser.add_argument('task',choices=['build','test'])
    parser.add_argument('phase',nargs='?',choices=list('012345'))
    args=parser.parse_args()
    if args.task=='test' and args.phase is not None:
        parser.error('test expects no phase')
    sys.exit(supervised(args.task,args.phase or '4'))
