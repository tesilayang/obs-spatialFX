"""Package the actual installed and runtime-verified v3.7.1 payload."""
import hashlib,importlib.util,json,re,shutil,struct,subprocess,zipfile
from pathlib import Path
R=Path(__file__).resolve().parents[1];W=R/'work/v3.7.1';D=R/'dist/v3.7.1'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest().upper()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def require(ok,msg):
 if not ok:raise RuntimeError(msg)
def write(p,v):p.write_text(json.dumps(v,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
def archive(p,items):
 entries={}
 with zipfile.ZipFile(p,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
  for name,file in sorted(items):
   data=file.read_bytes();z.writestr(name,data);entries[name]=dict(bytes=len(data),sha256=hashlib.sha256(data).hexdigest().upper())
  z.writestr('CONTENTS_SHA256.json',json.dumps(entries,ensure_ascii=False,indent=2))
 with zipfile.ZipFile(p) as z:
  require(z.testzip() is None,'ZIP CRC error')
  require(all(hashlib.sha256(z.read(n)).hexdigest().upper()==v['sha256'] for n,v in entries.items()),'ZIP manifest mismatch')
 return entries
def main():
 require(not D.exists(),'Preserve earlier delivery')
 dll=R/'build/obs-spatial-fx.dll';setup=R/'build/OBS_Spatial_FX_V3.7.1_Setup.exe';shader=R/'data/effects/spatial.effect'
 spec=importlib.util.spec_from_file_location('payload',R/'tools/package_v370.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);resources=m.resources(setup)
 require(len(resources)==23 and next(x['sha256'] for x in resources if x['id']==101)==sha(dll),'Embedded DLL differs')
 raw=setup.read_bytes();pe=struct.unpack_from('<I',raw,0x3c)[0];require(raw[pe:pe+4]==b'PE\0\0' and struct.unpack_from('<H',raw,pe+4)[0]==0x8664,'Installer not actual x64 PE')
 exits={}
 for name in ['final-bridge','restart-bridge','shutdown-recheck-bridge']:
  p=read(W/name/'installed-path.json');require(p['InstalledHash']==sha(dll) and p['LoadedModules'] and all(x['Sha256']==sha(dll) for x in p['LoadedModules']),'Loaded payload differs '+name)
  exits[name]=read(W/name/'exit-status.json')
  if name!='final-bridge':require(exits[name]['exitCode']==0,'OBS did not exit normally '+name)
  log=(W/name/'obs-runtime.log').read_text(encoding='utf-8-sig');require('module 3.7.1 loaded, OBS=33.0.1' in log,'Wrong plugin or OBS version')
  require(not re.search(r'Not all shader parameters|effect compilation failed|geometry shader failed|spatial polygon budget exceeded',log),'Runtime pipeline error')
 for name,minPass in [('final-native',30),('final-extra',14),('restart',4)]:
  checks=read(W/name/'checks.json');require(sum(x['status']=='PASS' for x in checks)>=minPass and not any(x['status']=='FAIL' for x in checks),'Incomplete native verification '+name)
 rows=read(W/'final-performance/performance.json')['rows'];require(len(rows)==3 and all(r['seconds']>=60 and r['gpuStatus']=='PASS' and r['cameraMotionPixelDelta']>.1 for r in rows),'Final performance evidence incomplete')
 require(all(r['status']=='PASS' for r in rows if r['lights']==0),'Baseline or primary facing performance failed')
 instrumented16=read(W/'final-performance16/performance.json')['rows'];require(len(instrumented16)==1,'Missing instrumented pressure evidence')
 for count in (16,32):
  pressure=read(W/f'counter-isolation{count}/performance.json')['rows']
  require(len(pressure)==1 and pressure[0]['layers']==count and pressure[0]['status']=='PASS' and pressure[0]['seconds']>=60 and pressure[0]['gpuStatus']=='NOT RUN','Uninstrumented pressure verification failed')
 observations=[dict(name=r['name'],layers=r['layers'],status=r['status'],skipped=r['skipped'],meanFPS=r['meanFPS'],gpuStatus=r['gpuStatus']) for r in rows+instrumented16 if r['status']!='PASS']
 report=(R/'docs/v3.7.1/TEST_REPORT.md').read_text(encoding='utf-8');require(not observations or all(s in report for s in ['FAIL','32','53','NOT RUN']),'Failed samples missing from report')
 if exits['final-bridge']['exitCode']!=0:require((W/'final-bridge/driver-shutdown-crash.txt').is_file() and all(s in report for s in ['FAIL','amdxx64.dll','退出']),'Abnormal exit evidence missing')
 shutdown=read(W/'shutdown-pressure32/performance.json')['rows'];require(len(shutdown)==1 and shutdown[0]['status']=='PASS' and shutdown[0]['seconds']>=60,'Fresh-process pressure recheck failed')
 require('100% tests passed out of 10' in (W/'tests-final.log').read_text(encoding='utf-8-sig'),'Scoped tests not passed')
 cleanup=read(W/'cleanup.json');require(cleanup['status']=='PASS' and cleanup['configRestored'] and cleanup['qaRemoved'],'Environment not restored')
 D.mkdir(parents=True)
 shutil.copy2(setup,D/setup.name)
 for name in ['IMPLEMENTATION.md','TEST_REPORT.md','RELEASE_NOTES.md']:shutil.copy2(R/'docs/v3.7.1'/name,D/name)
 files=subprocess.check_output(['git','ls-files','-z','--cached','--others','--exclude-standard'],cwd=R).decode('utf-8').split('\0');prefixes=('src/','data/','tests/','tools/','installer/','cmake/','.github/','docs/v3.7.1/','docs/architecture/');fixed={'CMakeLists.txt','README.md','BUILDING.md','LICENSE','AGENTS.md','DEVELOPMENT_STANDARDS.md','.gitignore','docs/v3.4.1/ALGORITHM_PROVENANCE.md'}
 source=[]
 for name in sorted(set(files)):
  p=R/name
  if p.is_file() and (name in fixed or name.startswith(prefixes)):
   require(p.suffix.lower() not in {'.dll','.exe','.pdb','.obj','.pyc','.lib','.key','.pem','.pfx'},'Forbidden source file '+name);source.append((name,p))
 sourceManifest=archive(D/'OBS_Spatial_FX_V3.7.1_Source.zip',source)
 write(D/'PAYLOAD_MANIFEST.json',dict(version='3.7.1',baseCommit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=R).decode().strip(),source='current working tree including v3.7.1 changes',dll=sha(dll),shader=sha(shader),installer=sha(setup),resources=resources,sourceFiles=len(sourceManifest),failedPerformanceSamples=observations,obsExitResults=exits))
 evidence=[]
 for directory in ['final-native','final-extra','final-performance','final-performance16','counter-isolation16','counter-isolation32','shutdown-pressure32','final-bridge','restart','restart-bridge','shutdown-recheck-bridge']:
  for p in (W/directory).rglob('*'):
   if p.is_file() and p.suffix.lower() in ('.json','.log','.png','.txt') and not p.name.startswith('native-command') and not p.name.startswith('native-answer'):
    evidence.append((p.relative_to(W).as_posix(),p))
 for name in ['build-final.log','tests-final.log','native-final.log','extra-final.log','performance-final.log','performance16-final.log','counter-isolation16.log','counter-isolation32.log','shutdown-pressure32.log','restart.log','install-final.log','install-final.json','cleanup.json','red-test.log','review-red-tests.log','review-green-tests.log','hardware.json']:
  p=W/name
  if p.exists():evidence.append((name,p))
 # Preserve the failed candidate sample without presenting it as final acceptance.
 evidence.append(('draft-performance/performance.json',W/'performance/performance.json'))
 evidence.extend((name,D/name) for name in ['PAYLOAD_MANIFEST.json','TEST_REPORT.md']);archive(D/'OBS_Spatial_FX_V3.7.1_Evidence.zip',evidence)
 (D/'SHA256SUMS.txt').write_text(''.join(sha(p)+'  '+p.name+'\n' for p in sorted(D.iterdir()) if p.is_file()),encoding='utf-8')
 print(json.dumps(dict(status='PASS',version='3.7.1',sourceFiles=len(source),embeddedResources=len(resources),assets=[dict(name=p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in sorted(D.iterdir())]),ensure_ascii=False,indent=2))
if __name__=='__main__':main()
