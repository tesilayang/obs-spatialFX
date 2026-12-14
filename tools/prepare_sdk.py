import pathlib,struct,subprocess,sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
from workspace_audit import local, RUNTIME, EXE, verify
import json
if sys.argv[1:] != ['--provision'] or not sys.stdin.isatty():
    raise SystemExit('BLOCKED: no external OBS or unattended SDK changes. See BUILDING.md.')
OBS = local(ROOT, ROOT/RUNTIME)
OUT = local(ROOT, ROOT/'shared/toolchain/sdk')
if OUT.exists() and any(OUT.iterdir()):
    raise SystemExit('BLOCKED: preserve the existing SDK; no automatic rebuild')
assets = json.loads(local(ROOT, ROOT/'shared/assets-manifest.json').read_text(encoding='utf-8'))['assets']
verify(local(ROOT, ROOT/EXE), next(row['sha256'] for row in assets if row['path']==EXE.as_posix()))
for library in ('obs.dll', 'obs-frontend-api.dll'):
    if not local(ROOT, OBS/'bin/64bit'/library).is_file():
        raise SystemExit('Missing shared '+library)
if input(f'Operator only: generate two .lib/.def pairs from {OBS} in {OUT}? Type CREATE SDK: ') != 'CREATE SDK':
    raise SystemExit('Cancelled')
OUT.mkdir(parents=True,exist_ok=True)
def exports(path):
    data=path.read_bytes(); pe=struct.unpack_from('<I',data,0x3c)[0]
    nsec=struct.unpack_from('<H',data,pe+6)[0]; optsize=struct.unpack_from('<H',data,pe+20)[0]; opt=pe+24
    assert struct.unpack_from('<H',data,opt)[0]==0x20b,'64-bit PE required'
    table=opt+optsize
    sections=[struct.unpack_from('<IIII',data,table+i*40+8) for i in range(nsec)]
    def offset(rva):
        for vsize,va,rsize,raw in sections:
            if va<=rva<va+max(vsize,rsize):return raw+rva-va
        raise ValueError(f'unmapped RVA {rva:x}')
    rva,size=struct.unpack_from('<II',data,opt+112)
    directory=offset(rva)
    count=struct.unpack_from('<I',data,directory+24)[0]; names=offset(struct.unpack_from('<I',data,directory+32)[0])
    result=[]
    for i in range(count):
        pos=offset(struct.unpack_from('<I',data,names+i*4)[0]); end=data.index(0,pos)
        result.append(data[pos:end].decode('ascii'))
    return result
for name in ['obs','obs-frontend-api']:
    names=exports(OBS/'bin/64bit'/f'{name}.dll')
    dest=OUT/f'{name}.def';dest.write_text(f'LIBRARY "{name}.dll"\nEXPORTS\n'+'\n'.join(names)+'\n')
    subprocess.run(['lib.exe','/nologo','/machine:x64','/def:'+str(dest),'/out:'+str(OUT/f'{name}.lib')],check=True)
    print(name,len(names),'exports; generated import library from shared OBS DLL')
