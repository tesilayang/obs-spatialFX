"""Package the scoped v3.8.0 UI correction without replacing earlier artifacts."""
import hashlib,importlib.util,json,re,shutil,struct,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];W=R/'work/v3.8.0/ui-fix-20261208';D=R/'dist/v3.8.0-ui-fix-20261208'
spec=importlib.util.spec_from_file_location('v380',R/'tools/package_v380.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
sha,read,require,write,archive=m.sha,m.read,m.require,m.write,m.archive

def main():
 require(not D.exists(),'Preserve earlier delivery')
 dll=R/'build/obs-spatial-fx.dll';setup=R/'build/OBS_Spatial_FX_V3.8.0_Setup.exe'
 resourceSpec=importlib.util.spec_from_file_location('resource',R/'tools/package_v370.py');resource=importlib.util.module_from_spec(resourceSpec);resourceSpec.loader.exec_module(resource)
 resources=resource.resources(setup);require(len(resources)==24 and next(x['sha256'] for x in resources if x['id']==101)==sha(dll),'Embedded resources differ')
 raw=setup.read_bytes();offset=struct.unpack_from('<I',raw,0x3c)[0];require(raw[offset:offset+4]==b'PE\0\0' and struct.unpack_from('<H',raw,offset+4)[0]==0x8664,'Installer not actual x64 PE')
 install=read(W/'install-final.json');require(install['exitCode']==0 and install['build']==install['installed']==sha(dll),'Actual installation missing or different')
 loaded=read(W/'acceptance-bridge/installed-path.json');require(loaded['InstalledHash']==sha(dll) and loaded['LoadedModules'] and all(x['Sha256']==sha(dll) for x in loaded['LoadedModules']),'Runtime DLL differs')
 exit=read(W/'acceptance-bridge/exit-status.json');require(exit['exitCode']==0,'OBS normal exit missing')
 log=(W/'acceptance-bridge/obs-runtime.log').read_text(encoding='utf-8-sig');require('module 3.8.0 loaded, OBS=33.0.1' in log,'Wrong OBS/plugin version')
 require(not re.search(r'Not all shader parameters|effect compilation failed|geometry shader failed|spatial polygon budget exceeded|Error compiling',log),'Runtime shader errors')
 checks=read(W/'acceptance-native/checks.json');require(len(checks)>=24 and all(c['status']=='PASS' for c in checks),'Incomplete UI acceptance')
 tests=(W/'tests-final.log').read_text(encoding='utf-8-sig');require('100% tests passed out of 4' in tests,'Related CTest incomplete')
 cleanup=read(W/'cleanup.json');require(cleanup['configRestored'] and cleanup['qaRemoved'] and cleanup['noObs'],'Environment not restored')
 hashes=read(W/'unchanged-render-source-before.json');require(all(sha(R/n)==h for n,h in hashes.items()),'Unrelated render file changed')
 require(read(W/'unchanged-render-source.json')['status']=='PASS','Render source audit missing')
 D.mkdir(parents=True);shutil.copy2(setup,D/setup.name);shutil.copy2(R/'docs/v3.8.0/UI_FIX_20261208.md',D/'TEST_REPORT.md')
 files=subprocess.check_output(['git','ls-files','-z','--cached','--others','--exclude-standard'],cwd=R).decode('utf-8').split('\0')
 fixed={'CMakeLists.txt','README.md','BUILDING.md','LICENSE','AGENTS.md','DEVELOPMENT_STANDARDS.md','.gitignore','docs/v3.4.1/ALGORITHM_PROVENANCE.md'}
 prefixes=('src/','data/','tests/','tools/','installer/','cmake/','.github/','docs/v3.8.0/','docs/architecture/')
 source=[]
 for name in sorted(set(files)):
  p=R/name
  if p.is_file() and (name in fixed or name.startswith(prefixes)):
   require(p.suffix.lower() not in {'.dll','.exe','.pdb','.obj','.pyc','.lib','.key','.pem','.pfx'},'Forbidden source asset '+name);source.append((name,p))
 archive(D/'OBS_Spatial_FX_V3.8.0_Source.zip',source)
 write(D/'PAYLOAD_MANIFEST.json',dict(version='3.8.0',revision='ui-fix-20261208',source='current working tree snapshot',baseCommit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=R).decode().strip(),dll=sha(dll),installer=sha(setup),resources=resources,sourceFiles=len(source),checks=len(checks),relatedCtests=4,obsExit=exit,unchangedRenderFiles=len(hashes),performance='NOT RUN: UI-only fix; no prior-payload numbers reused',githubPublished=False))
 evidence=[]
 for directory in ['bridge','native','final-bridge','final-native','final-native-expanded','acceptance-bridge','acceptance-native']:
  for p in (W/directory).rglob('*'):
   if p.is_file() and p.suffix.lower() in {'.json','.png','.txt','.log'} and not p.name.startswith(('native-command','native-answer')):evidence.append((p.relative_to(W).as_posix(),p))
 for p in W.iterdir():
  if p.is_file() and p.suffix.lower() in {'.json','.txt','.log','.py'} and not p.name.startswith('config-before'):evidence.append((p.name,p))
 evidence.extend((n,D/n) for n in ['PAYLOAD_MANIFEST.json','TEST_REPORT.md'])
 archive(D/'OBS_Spatial_FX_V3.8.0_Evidence.zip',evidence)
 (D/'SHA256SUMS.txt').write_text(''.join(sha(p)+'  '+p.name+'\n' for p in sorted(D.iterdir()) if p.is_file()),encoding='utf-8')
 print(json.dumps(dict(status='PASS',version='3.8.0',revision='ui-fix-20261208',checks=len(checks),sourceFiles=len(source),assets=[dict(name=p.name,bytes=p.stat().st_size,sha256=sha(p)) for p in sorted(D.iterdir())]),ensure_ascii=False,indent=2))

if __name__=='__main__':main()
