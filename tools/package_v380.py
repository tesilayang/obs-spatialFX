"""Package the local v3.8.0 candidate from actual installed-payload evidence."""
import hashlib,importlib.util,json,re,shutil,struct,subprocess,zipfile
from pathlib import Path
if __name__ == '__main__':
    raise SystemExit('BLOCKED: historical entry point. See BUILDING.md for current delivery gates.')
R=Path(__file__).resolve().parents[1];W=R/'archive/versions/v3.8.0/evidence';D=R/'dist/v3.8.0'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest().upper()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def require(ok,message):
 if not ok:raise RuntimeError(message)
def write(p,v):p.write_text(json.dumps(v,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
def archive(path,items):
 entries={}
 with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
  for name,file in sorted(items):
   data=file.read_bytes();z.writestr(name,data);entries[name]=dict(bytes=len(data),sha256=hashlib.sha256(data).hexdigest().upper())
  z.writestr('CONTENTS_SHA256.json',json.dumps(entries,ensure_ascii=False,indent=2))
 with zipfile.ZipFile(path) as z:
  require(z.testzip() is None,'ZIP CRC failure')
  require(all(hashlib.sha256(z.read(n)).hexdigest().upper()==v['sha256'] for n,v in entries.items()),'ZIP manifest mismatch')
 return entries
def main():
 require(not D.exists(),'Preserve earlier delivery')
 dll=R/'build/obs-spatial-fx.dll';setup=R/'build/OBS_Spatial_FX_V3.8.0_Setup.exe'
 spec=importlib.util.spec_from_file_location('payload',R/'tools/package_v370.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);resources=m.resources(setup)
 require(len(resources)==24 and next(x['sha256'] for x in resources if x['id']==101)==sha(dll),'Installer resources or embedded DLL differ')
 raw=setup.read_bytes();pe=struct.unpack_from('<I',raw,0x3c)[0];require(raw[pe:pe+4]==b'PE\0\0' and struct.unpack_from('<H',raw,pe+4)[0]==0x8664,'Installer not actual x64 PE')
 runtime=[]
 for name in ['verified-bridge','restart-bridge']:
  p=read(W/name/'installed-path.json');require(p['InstalledHash']==sha(dll) and p['LoadedModules'] and all(x['Sha256']==sha(dll) for x in p['LoadedModules']),'Loaded payload differs '+name)
  exit=read(W/name/'exit-status.json');require(exit['exitCode']==0,'OBS normal exit missing '+name)
  log=(W/name/'obs-runtime.log').read_text(encoding='utf-8-sig');require('module 3.8.0 loaded, OBS=33.0.1' in log,'Wrong OBS/plugin version')
  require(not re.search(r'Not all shader parameters|effect compilation failed|geometry shader failed|spatial polygon budget exceeded|Error compiling',log),'Runtime pipeline error')
  runtime.append(dict(name=name,payload=p['InstalledHash'],exit=exit))
 results={}
 for name,minimum in [('verified-native',35),('verified-extra-final',16),('verified-echo-stage',3),('restart',4),('verified-ui',6)]:
  checks=read(W/name/'checks.json');require(sum(x['status']=='PASS' for x in checks)>=minimum and not any(x['status']=='FAIL' for x in checks),'Incomplete native verification '+name);results[name]={status:sum(x['status']==status for x in checks) for status in ['PASS','FAIL','BLOCKED','NOT RUN']}
 rows=read(W/'verified-performance/performance.json')['rows'];require(len(rows)==6 and all(r['status']=='PASS' and r['seconds']>=60 for r in rows),'Final installed performance checks missing or failed')
 ctest=(W/'implementation/tests-final.log').read_text(encoding='utf-8-sig');require('100% tests passed out of 16' in ctest,'Scoped CTest not complete')
 cleanup=read(W/'cleanup.json');require(cleanup['status']=='PASS' and cleanup['configRestored'] and cleanup['qaRemoved'],'Environment not restored')
 D.mkdir(parents=True);shutil.copy2(setup,D/setup.name)
 reports={
  'IMPLEMENTATION.md':R/'docs/v3.8.0/IMPLEMENTATION.md',
  'TEST_REPORT.md':R/'docs/testing/archive/v3.8.0/plugin-acceptance/TEST_REPORT.md',
  'RELEASE_NOTES.md':R/'docs/v3.8.0/RELEASE_NOTES.md',
 }
 for name,path in reports.items():shutil.copy2(path,D/name)
 files=subprocess.check_output(['git','ls-files','-z','--cached','--others','--exclude-standard'],cwd=R).decode('utf-8').split('\0')
 prefixes=('src/','data/','tests/','tools/','installer/','cmake/','.github/','docs/v3.8.0/','docs/architecture/')
 fixed={'CMakeLists.txt','README.md','BUILDING.md','LICENSE','AGENTS.md','DEVELOPMENT_STANDARDS.md','.gitignore','docs/v3.4.1/ALGORITHM_PROVENANCE.md'}
 source=[]
 for name in sorted(set(files)):
  p=R/name
  if p.is_file() and (name in fixed or name.startswith(prefixes)):
   require(p.suffix.lower() not in {'.dll','.exe','.pdb','.obj','.pyc','.lib','.key','.pem','.pfx'},'Forbidden source file '+name);source.append((name,p))
 required={'src/echo_composite.cpp','src/temporal_echo.cpp','src/particle_renderer.cpp','src/material_normal_gpu.cpp','src/gradient_editor.cpp','data/effects/fx15.body','tools/package_v380.py'}
 require(required<={n for n,p in source},'Source snapshot incomplete')
 sourceManifest=archive(D/'OBS_Spatial_FX_V3.8.0_Source.zip',source)
 write(D/'PAYLOAD_MANIFEST.json',dict(version='3.8.0',delivery='local candidate pending user confirmation; no GitHub publish',baseCommit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=R).decode().strip(),source='current working tree including v3.8.0 changes',dll=sha(dll),installer=sha(setup),resources=resources,sourceFiles=len(sourceManifest),runtime=runtime,checks=results,performance=rows and [{k:v for k,v in row.items() if k!='samples'} for row in rows],limitations=['3D prototype short samples only; full production 3D mode hidden','Integrated GPU unavailable','One-second tooltip visibility blocked in automated desktop session','Power and multihour soak not measured']))
 evidence=[]
 for directory in ['implementation','initial-bridge','initial-native','final-bridge','final-extra','final-performance','verified-bridge','verified-native','verified-extra','verified-extra-final','verified-ui','verified-echo-stage','verified-performance','restart','restart-bridge','lighting','integration-model','particle-3d-prototype']:
  for p in (W/directory).rglob('*'):
   if p.is_file() and p.suffix.lower() in {'.json','.log','.png','.txt','.csv','.md','.cmd','.cpp','.hpp','.ps1','.py'} and not p.name.startswith(('native-command','native-answer')):evidence.append((p.relative_to(W).as_posix(),p))
 for p in W.iterdir():
  if p.is_file() and p.suffix.lower() in {'.json','.log','.txt','.cmd'}:evidence.append((p.name,p))
 for p in (W/'generators').glob('*'):
  if p.is_file() and p.suffix.lower() in {'.json','.log','.png','.txt','.md','.cmd'}:evidence.append(('generator-component/'+p.name,p))
 evidence.extend((name,D/name) for name in ['PAYLOAD_MANIFEST.json','TEST_REPORT.md'])
 archive(D/'OBS_Spatial_FX_V3.8.0_Evidence.zip',evidence)
 (D/'SHA256SUMS.txt').write_text(''.join(sha(p)+'  '+p.name+'\n' for p in sorted(D.iterdir()) if p.is_file()),encoding='utf-8')
 print(json.dumps(dict(status='PASS',version='3.8.0',sourceFiles=len(source),embeddedResources=len(resources),assets=[dict(name=p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in sorted(D.iterdir())]),ensure_ascii=False,indent=2))
if __name__=='__main__':main()
