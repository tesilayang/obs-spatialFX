"""Verify actual v3.7.0 installer payload and package matching source/evidence."""
import argparse,ctypes,hashlib,json,re,shutil,struct,subprocess,zipfile
from pathlib import Path
if __name__ == '__main__':
    raise SystemExit('BLOCKED: historical entry point. See BUILDING.md for current delivery gates.')
ROOT=Path(__file__).resolve().parents[1]
TASK=ROOT/'work/v3.7.0';DIST=ROOT/'dist/v3.7.0'
def sha(data):return hashlib.sha256(data).hexdigest().upper()
def digest(path):return sha(path.read_bytes())
def read(path):return json.loads(path.read_text(encoding='utf-8-sig'))
def require(ok,message):
 if not ok:raise RuntimeError(message)
def dump(path,value):path.write_text(json.dumps(value,ensure_ascii=False,indent=2),encoding='utf-8')
def archive(path,items):
 manifest={}
 with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
  for label,p in sorted(items):
   data=p.read_bytes();z.writestr(label,data);manifest[label]=dict(size=len(data),sha256=sha(data))
  z.writestr('CONTENTS_SHA256.json',json.dumps(manifest,ensure_ascii=False,indent=2))
 with zipfile.ZipFile(path) as z:
  require(z.testzip() is None,'ZIP integrity failure')
  for name,entry in manifest.items():require(sha(z.read(name))==entry['sha256'],'ZIP hash mismatch: '+name)
 return manifest
def resources(installer):
 kernel=ctypes.WinDLL('kernel32',use_last_error=True)
 kernel.LoadLibraryExW.argtypes=[ctypes.c_wchar_p,ctypes.c_void_p,ctypes.c_uint];kernel.LoadLibraryExW.restype=ctypes.c_void_p
 kernel.FindResourceW.argtypes=[ctypes.c_void_p,ctypes.c_void_p,ctypes.c_void_p];kernel.FindResourceW.restype=ctypes.c_void_p
 kernel.SizeofResource.argtypes=[ctypes.c_void_p,ctypes.c_void_p];kernel.SizeofResource.restype=ctypes.c_uint
 kernel.LoadResource.argtypes=[ctypes.c_void_p,ctypes.c_void_p];kernel.LoadResource.restype=ctypes.c_void_p
 kernel.LockResource.argtypes=[ctypes.c_void_p];kernel.LockResource.restype=ctypes.c_void_p;kernel.FreeLibrary.argtypes=[ctypes.c_void_p]
 handle=kernel.LoadLibraryExW(str(installer),None,2);require(handle,'Installer resource load failed');result=[]
 try:
  for rid,name in re.findall(r'(\d+) RCDATA "([^"]+)"',(ROOT/'build/generated/setup.rc').read_text(encoding='utf-8')):
   r=kernel.FindResourceW(handle,int(rid),10);require(r,'Missing resource '+rid);data=ctypes.string_at(kernel.LockResource(kernel.LoadResource(handle,r)),kernel.SizeofResource(handle,r));path=Path(name)
   require(data==path.read_bytes(),'Embedded payload differs from current file '+name)
   require(path.name.lower() not in ('obs.dll','qt6core.dll','qt6gui.dll','qt6widgets.dll','spatial-qa-driver.dll'),'Forbidden runtime payload')
   result.append(dict(id=int(rid),name=path.name,size=len(data),sha256=sha(data)))
 finally:kernel.FreeLibrary(handle)
 return result
def main(commit=None):
 DIST.mkdir(parents=True,exist_ok=True);installer=ROOT/'build/OBS_Spatial_FX_V3.7.0_Setup.exe';dll=ROOT/'build/obs-spatial-fx.dll'
 exe=installer.read_bytes();offset=struct.unpack_from('<I',exe,0x3c)[0];require(exe[offset:offset+4]==b'PE\0\0' and struct.unpack_from('<H',exe,offset+4)[0]==0x8664,'Installer must be a real x64 PE')
 payload=resources(installer);require(next(x['sha256'] for x in payload if x['id']==101)==digest(dll),'Embedded DLL differs')
 for folder in ('final-bridge','restart-bridge'):
  p=read(TASK/folder/'installed-path.json');require(p['InstalledHash']==digest(dll),'Installed DLL differs');require(p['LoadedModules'] and all(x['Sha256']==digest(dll) for x in p['LoadedModules']),'Loaded DLL differs');require(read(TASK/folder/'exit-status.json')['exitCode']==0,'OBS normal exit missing')
  log=(TASK/folder/'obs-runtime.log').read_text(encoding='utf-8-sig');require('module 3.7.0 loaded, OBS=33.0.1' in log,'Wrong runtime version');require(not re.search(r'Not all shader parameters|effect compilation failed|geometry shader failed|spatial polygon budget exceeded',log),'Runtime pipeline error')
 for folder,minimum in [('final-qa',7),('final-persistence',67),('final-ui',15),('extra-gpu',5),('restart',2)]:
  checks=read(TASK/folder/'checks.json');require(sum(x['status']=='PASS' for x in checks)>=minimum and not any(x['status']=='FAIL' for x in checks),'Incomplete/failed '+folder)
 for folder,count in [('performance',15),('performance-dynamic',3)]:
  rows=read(TASK/folder/'performance.json')['rows'];require(len(rows)==count and all(r['status']=='PASS' and r['durationSeconds']>=60 and r['gpuCounterStatus']=='PASS' for r in rows),'Performance missing or failed '+folder)
 ctest=(TASK/'tests-candidate.log').read_text(encoding='utf-8-sig')
 require(re.search(r'100% tests passed(?:, 0 tests failed)? out of 15',ctest) and len(re.findall(r'Test\s+#\d+:.*Passed',ctest))==15,'Scoped CTest not complete')
 cleanup=read(TASK/'cleanup.json');require(cleanup['status']=='PASS' and cleanup['qaRemoved'] and cleanup['configRestored'] and cleanup['registeredVersion']=='3.7.0','Cleanup not verified')
 files=subprocess.check_output(['git','ls-files','-z','--cached','--others','--exclude-standard'],cwd=ROOT).decode().split('\0')
 prefixes=('src/','data/','tests/','tools/','installer/','cmake/','.github/','docs/v3.7.0/','docs/architecture/')
 fixed={'CMakeLists.txt','README.md','BUILDING.md','LICENSE','AGENTS.md','DEVELOPMENT_STANDARDS.md','.gitignore'}
 items=[]
 for name in sorted(set(files)):
  path=ROOT/name
  if path.is_file() and (name.startswith(prefixes) or name in fixed):
   require(path.suffix.lower() not in {'.dll','.exe','.pdb','.obj','.pyc','.lib','.key','.pem','.pfx'},'Unexpected source file: '+name);items.append((name,path))
 required={'src/spatial_assembly.cpp','src/spatial_occlusion.cpp','src/shadow_cube.hpp','tests/v370_probe.py','tests/v370_persistence.py','tests/v370_ui_acceptance.py','tools/package_v370.py'};require(required<={n for n,p in items},'Source snapshot incomplete')
 if commit:
  commit=subprocess.check_output(['git','rev-parse',commit],cwd=ROOT).decode().strip()
  for name,path in items:
   require(subprocess.check_output(['git','show',commit+':'+name],cwd=ROOT)==path.read_bytes(),'Source differs from release commit: '+name)
  source=DIST/'OBS_Spatial_FX_V3.7.0_Source.zip';subprocess.run(['git','archive','--format=zip','-o',str(source),commit],cwd=ROOT,check=True)
  with zipfile.ZipFile(source) as z:
   require(z.testzip() is None,'Committed source ZIP corrupt');manifest={n:dict(size=z.getinfo(n).file_size,sha256=sha(z.read(n))) for n in z.namelist() if not n.endswith('/')}
  dump(DIST/'SOURCE_MANIFEST.json',dict(commit=commit,files=manifest))
 else:manifest=archive(DIST/'OBS_Spatial_FX_V3.7.0_Source.zip',items)
 shutil.copy2(installer,DIST/installer.name);shutil.copy2(ROOT/'docs/v3.7.0/manual/index.html',DIST/'OBS_Spatial_FX_V3.7.0_Manual.html')
 for name in ['TEST_REPORT.md','PUBLISH_REPORT.md','RELEASE_NOTES.md']:shutil.copy2(ROOT/'docs/v3.7.0'/name,DIST/name)
 dump(DIST/'PAYLOAD_MANIFEST.json',dict(version='3.7.0',source='exact Git commit' if commit else 'exact local workspace snapshot',commit=commit,baseCommit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT).decode().strip(),sourceFiles=len(manifest),dll=digest(dll),installer=digest(installer),resources=payload))
 evidence=[]
 for path in TASK.rglob('*'):
  if path.is_file() and path.name!='package.log' and path.suffix.lower() in ('.json','.jsonl','.log','.png','.txt') and not any(x in path.parts for x in ('runtime-config-after','runtime-backup-extracted','runtime-local-plugin-draft','geometry-link')):
   evidence.append((path.relative_to(TASK).as_posix(),path))
 # Never include the preserved earlier release or recursive source/evidence packages.
 evidence=[(name,p) for name,p in evidence if not name.startswith('pre-publication-dist/')]
 evidence.extend(('publication/'+p.name,p) for p in (ROOT/'work/publish-v370').iterdir() if p.is_file() and p.suffix in ('.json','.log','.png') and p.name not in ('online-verification.json','ONLINE_VERIFICATION.json'))
 evidence.extend((name,DIST/name) for name in ('TEST_REPORT.md','PAYLOAD_MANIFEST.json'));archive(DIST/'OBS_Spatial_FX_V3.7.0_Evidence.zip',evidence)
 sums=DIST/'SHA256SUMS.txt';sums.write_text(''.join(digest(p)+'  '+p.name+'\n' for p in sorted(DIST.iterdir()) if p.is_file() and p!=sums),encoding='utf-8')
 print('PASS',len(manifest),'source files,',len(evidence),'evidence files,',len(payload),'embedded resources')
if __name__=='__main__':
 parser=argparse.ArgumentParser();parser.add_argument('--commit');args=parser.parse_args();main(args.commit)
