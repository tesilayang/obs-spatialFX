"""Publish the reviewed v3.7.0 snapshot and verify GitHub bytes without checking out."""
import argparse,base64,concurrent.futures,hashlib,json,os,subprocess,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
WORK=ROOT/'work/publish-v370';DIST=ROOT/'dist/v3.7.0'
GH='gh';REPO='tesilayang/obs-spatialFX';TAG='v3.7.0'
def raw(*args,**kw):return subprocess.check_output(args,cwd=ROOT,**kw)
def run(*args,**kw):return raw(*args,**kw).decode('utf-8').strip()
def api(path):return json.loads(run(GH,'api',path))
def post(path,value,method='POST',label='request'):
 p=WORK/(label+'.json');dump(p,value)
 return json.loads(run(GH,'api','--method',method,path,'--input',str(p)))
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest().upper()
def dump(path,value):path.write_text(json.dumps(value,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
def require(ok,message):
 if not ok:raise RuntimeError(message)
def snapshot():
 WORK.mkdir(parents=True,exist_ok=True)
 remote=api('repos/'+REPO+'/branches/main')['commit']['sha']
 if remote!=run('git','rev-parse','origin/main'):subprocess.run(['git','fetch','origin','main'],cwd=ROOT,check=True)
 parent=run('git','rev-parse','origin/main');index=WORK/'publication.index'
 require(not index.exists(),'Preserve existing publication index; use its recorded commit')
 env=dict(os.environ,GIT_INDEX_FILE=str(index))
 subprocess.run(['git','read-tree',parent],cwd=ROOT,env=env,check=True)
 prefixes=['src','data','tests','tools','installer','cmake','.github','docs/architecture','docs/v3.7.0','docs/v3.6.6']
 fixed=['README.md','BUILDING.md','CMakeLists.txt','LICENSE','AGENTS.md','DEVELOPMENT_STANDARDS.md','.gitignore']
 paths=[p for p in prefixes+fixed if (ROOT/p).exists()]
 subprocess.run(['git','-c','core.autocrlf=false','add','--all','--',*paths],cwd=ROOT,env=env,check=True)
 tree=run('git','write-tree',env=env)
 changes=run('git','-c','core.quotepath=false','diff','--cached','--stat',parent,env=env)
 (WORK/'commit-diff.txt').write_text(changes+'\n',encoding='utf-8')
 names=run('git','-c','core.quotepath=false','diff','--cached','--name-only',parent,env=env).splitlines()
 require(names and all(not p.startswith(('work/','dist/','runtime/','third_party/','msvc/','tools/sdk/')) for p in names),'Forbidden snapshot path')
 require(all(Path(p).suffix.lower() not in ('.exe','.dll','.pdb','.lib','.obj','.pyc','.pem','.key','.pfx') for p in names),'Forbidden compiled/secret file')
 commit=run('git','commit-tree',tree,'-p',parent,input=b'Release v3.7.0: world-space assembly, occlusion, shadows and complete manual\n')
 subprocess.run(['git','update-ref','refs/heads/codex/v3.7.0-publication',commit],cwd=ROOT,check=True)
 dump(WORK/'commit.json',dict(parent=parent,commit=commit,tree=tree,changedFiles=names,branch='codex/v3.7.0-publication'))
 print(json.dumps(dict(commit=commit,changedFiles=len(names))),flush=True)
def api_push(commit,parent):
 """Transfer identical Git objects through REST when github.com Git is unreachable."""
 prefix='repos/'+REPO
 current=api(prefix+'/branches/main')['commit']['sha']
 require(current in (parent,commit),'Remote main advanced; refuse overwrite')
 if current==parent:
  base=api(prefix+'/git/commits/'+parent)['tree']['sha']
  known={x['sha'] for x in api(prefix+'/git/trees/'+base+'?recursive=1')['tree'] if x['type']=='blob'}
  entries=[];blobs=[]
  for line in run('git','-c','core.quotepath=false','ls-tree','-r',commit).splitlines():
   info,name=line.split('\t',1);mode,kind,sha=info.split();entry=dict(path=name,mode=mode,type=kind,sha=sha)
   if sha not in known:
    data=raw('git','show',commit+':'+name)
    if Path(name).suffix.lower() in ('.png','.jpg','.jpeg','.webp','.gif','.woff','.woff2') or len(data)>1000000:
     blobs.append((sha,data))
    else:
     try:entry=dict(path=name,mode=mode,type=kind,content=data.decode('utf-8'))
     except UnicodeDecodeError:blobs.append((sha,data))
   entries.append(entry)
  def upload(item):
   sha,data=item;out=post(prefix+'/git/blobs',dict(encoding='base64',content=base64.b64encode(data).decode()),label='blob-'+sha);require(out['sha']==sha,'REST blob differs');return sha
  with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
   for sha in pool.map(upload,dict(blobs).items()):print('Uploaded blob '+sha[:10],flush=True)
  tree=post(prefix+'/git/trees',dict(tree=entries),label='source-tree')
  require(tree['sha']==run('git','rev-parse',commit+'^{tree}'),'REST tree differs')
  fields=run('git','show','-s','--format=%an%x00%ae%x00%aI%x00%cn%x00%ce%x00%cI',commit).split('\0')
  msg=raw('git','cat-file','commit',commit).split(b'\n\n',1)[1].decode('utf-8')
  out=post(prefix+'/git/commits',dict(message=msg,tree=tree['sha'],parents=[parent],author=dict(name=fields[0],email=fields[1],date=fields[2]),committer=dict(name=fields[3],email=fields[4],date=fields[5])),label='source-commit')
  require(out['sha']==commit,'REST commit differs')
  post(prefix+'/git/refs/heads/main',dict(sha=commit,force=False),method='PATCH',label='update-main')
 tag=run(GH,'api',prefix+'/git/matching-refs/tags/'+TAG)
 matches=json.loads(tag)
 exact=next((x for x in matches if x['ref']=='refs/tags/'+TAG),None)
 if exact:require(exact['object']['sha']==commit,'Existing tag differs')
 else:post(prefix+'/git/refs',dict(ref='refs/tags/'+TAG,sha=commit),label='create-tag')
def publish():
 commit=json.loads((WORK/'commit.json').read_text())['commit']
 require(api('repos/'+REPO+'/branches/main')['commit']['sha']==json.loads((WORK/'commit.json').read_text())['parent'],'Remote main advanced; rebuild snapshot')
 subprocess.run(['git','tag',TAG,commit],cwd=ROOT,check=True)
 pushed=subprocess.run(['git','push','origin',commit+':refs/heads/main','refs/tags/'+TAG],cwd=ROOT)
 if pushed.returncode:api_push(commit,json.loads((WORK/'commit.json').read_text())['parent'])
 subprocess.run([GH,'release','create',TAG,'--repo',REPO,'--verify-tag','--target',commit,'--title','OBS Spatial FX v3.7.0','--notes-file',str(ROOT/'docs/v3.7.0/RELEASE_NOTES.md'),'--draft'],cwd=ROOT,check=True)
 files=[str(p) for p in sorted(DIST.iterdir()) if p.is_file()]
 subprocess.run([GH,'release','upload',TAG,'--repo',REPO,*files],cwd=ROOT,check=True)
 subprocess.run([GH,'release','edit',TAG,'--repo',REPO,'--draft=false','--latest'],cwd=ROOT,check=True)
 print('Published '+TAG,flush=True)
def verify():
 commit=json.loads((WORK/'commit.json').read_text())['commit'];checks=[]
 def check(ok,name):
  checks.append(dict(name=name,status='PASS' if ok else 'FAIL'));dump(WORK/'online-verification.json',dict(commit=commit,checks=checks));require(ok,name);print('PASS '+name,flush=True)
 repo=api('repos/'+REPO);check(repo['visibility']=='public' and repo['default_branch']=='main','public repo and main')
 check(api('repos/'+REPO+'/branches/main')['commit']['sha']==commit,'main matches release commit')
 tag=api('repos/'+REPO+'/git/ref/tags/'+TAG)['object'];check(tag['type']=='commit' and tag['sha']==commit,'tag matches source commit')
 tree=api('repos/'+REPO+'/git/trees/'+commit+'?recursive=1');online={x['path']:x['sha'] for x in tree['tree'] if x['type']=='blob'}
 local={s.split('\t',1)[1]:s.split()[2] for s in run('git','-c','core.quotepath=false','ls-tree','-r',commit).splitlines()}
 check(not tree['truncated'] and online==local,'every remote source blob matches commit')
 for name in ['README.md','DEVELOPMENT_STANDARDS.md','docs/v3.7.0/manual/index.html']:
  data=raw(GH,'api','repos/'+REPO+'/contents/'+name+'?ref='+commit,'-H','Accept: application/vnd.github.raw+json')
  check(data==(ROOT/name).read_bytes(),'online bytes '+name)
 with zipfile.ZipFile(DIST/'OBS_Spatial_FX_V3.7.0_Source.zip') as z:
  names={n for n in z.namelist() if not n.endswith('/')};check(names==set(local),'source ZIP contains complete commit tree')
  check(all(hashlib.sha1(b'blob '+str(len(z.read(n))).encode()+b'\0'+z.read(n)).hexdigest()==local[n] for n in names),'every source ZIP blob equals commit')
 release=api('repos/'+REPO+'/releases/tags/'+TAG);check(not release['draft'] and not release['prerelease'] and api('repos/'+REPO+'/releases/latest')['tag_name']==TAG,'published latest release')
 check(release['body'].strip()==(ROOT/'docs/v3.7.0/RELEASE_NOTES.md').read_text(encoding='utf-8').strip(),'change-only release notes')
 wanted={p.name:p for p in DIST.iterdir() if p.is_file()};assets={a['name']:a for a in release['assets']}
 check(set(wanted)==set(assets),'release asset names')
 for name,p in wanted.items():
  a=assets[name];check(a['size']==p.stat().st_size and a.get('digest','').lower()=='sha256:'+digest(p).lower(),'online size and SHA256 '+name)
 downloaded=WORK/'downloaded';downloaded.mkdir(exist_ok=True)
 def download(name):
  a=assets[name];p=downloaded/name
  with p.open('wb') as f:subprocess.run([GH,'api',f'repos/{REPO}/releases/assets/{a["id"]}','-H','Accept: application/octet-stream'],cwd=ROOT,stdout=f,check=True,timeout=240)
  return name,digest(p)==digest(wanted[name])
 with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
  for name,ok in pool.map(download,wanted):check(ok,'downloaded SHA256 '+name)
 proof=dict(status='PASS',version='3.7.0',commit=commit,release=release['html_url'],checks=checks,assets=[dict(name=n,bytes=p.stat().st_size,sha256=digest(p)) for n,p in wanted.items()],transport='GitHub REST asset API')
 target=WORK/'ONLINE_VERIFICATION.json';dump(target,proof)
 subprocess.run([GH,'release','upload',TAG,'--repo',REPO,str(target)],cwd=ROOT,check=True)
 a=next(a for a in api('repos/'+REPO+'/releases/tags/'+TAG)['assets'] if a['name']==target.name)
 require(a['size']==target.stat().st_size and a['digest'].lower()=='sha256:'+digest(target).lower(),'Uploaded online proof differs')
 print(release['html_url'],flush=True)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--snapshot',action='store_true');p.add_argument('--publish',action='store_true');p.add_argument('--verify',action='store_true');a=p.parse_args()
 if a.snapshot:snapshot()
 if a.publish:publish()
 if a.verify:verify()
