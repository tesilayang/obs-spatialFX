"""1080p60 installed-payload matrix; every measured workload lasts >=60 seconds."""
import argparse,copy,json,statistics,time,subprocess
from pathlib import Path
from v370_probe import Probe,dump
from PIL import Image,ImageDraw

def main(a):
 p=Probe(a.bridge,a.out);rows=[];dynamicUuid=None
 if a.dynamic:
  frames=[]
  for i in range(20):
   im=Image.new('RGBA',(256,256),(0,0,0,0));d=ImageDraw.Draw(im);x=25+i*5;d.ellipse((x,0,x+90,90),fill='#ff4477');d.rectangle((x+10,80,x+80,255),fill='#7755ee');frames.append(im)
  path=(a.out/'dynamic-alpha.gif').resolve();frames[0].save(path,save_all=True,append_images=frames[1:],duration=40,loop=0,disposal=2,transparency=0)
  name=p.stage+' dynamic alpha';p.o.call('CreateInput',dict(sceneName=p.scene,inputName=name,inputKind='image_source',inputSettings={'file':str(path)},sceneItemEnabled=False));dynamicUuid=next(x['inputUuid'] for x in p.o.call('GetInputList')['inputs'] if x['inputName']==name)
 for count in ((32,) if a.dynamic else (6,16,32)):
  base=copy.deepcopy(p.base);base['layers']=copy.deepcopy(base['layers'][:2])
  for i in range(count-2):
   layer=copy.deepcopy(p.layers[2]);layer.update(instance_id='perf-actor-'+str(i),surface_role=6,parent_instance_id='floor',animation_space='floor_local',x=(i%6-2.5)*180,z=(i//6-2)*140,anchor_u=.5,anchor_v=1,sx=.5,sy=.5,rim_light=False);base['layers'].append(layer)
   if dynamicUuid:layer.update(uuid=dynamicUuid,import_width=256,import_height=256,sx=.6,sy=1.2)
  for mode,lights in ([('off',0),('hard',4),('soft',4)] if a.dynamic else [('off',0),('hard',1),('soft',1),('hard',4),('soft',4)]):
   m=copy.deepcopy(base);m.update(fx_enabled=lights>0,light_enabled=lights>0,light_present=True,light_softness=20 if mode=='soft' else 0,light_size=0)
   m['extra_lights']=[]
   if lights==4:
    for i in range(3):m['extra_lights'].append(dict(schema_version=7,light_enabled=True,light_present=True,light_instance_id='perf-light-'+str(i),light_x=(-1 if i%2 else 1)*(350+i*150),light_y=-350-i*150,light_z=-500+i*300,light_range=5000,light_ambient=.15,light_intensity=.5,light_rim=0,light_size=0,light_softness=m['light_softness'],shadows_enabled=True,shadow_opacity=.7))
   label=f'{count}-{mode}-{lights}';p.put(m);time.sleep(3)
   warm=p.n.get()['_metrics'];before=p.o.call('GetStats');samples=[];start=time.monotonic();print('START '+label,flush=True)
   counter=a.out/('gpu-'+label+'.json');sampler=subprocess.Popen(['powershell','-NoProfile','-File',str(a.gpu_script),'-Output',str(counter.resolve()),'-ProcessId',str(a.pid),'-Seconds','60'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
   while time.monotonic()-start<60:
    time.sleep(1);samples.append(p.o.call('GetStats'))
   gpuLog=sampler.communicate(timeout=30)[0].decode(errors='replace');after=p.n.get()['_metrics'];duration=time.monotonic()-start
   row=dict(name=label,dynamicAlpha=bool(dynamicUuid),layers=count,lights=lights,shadow=mode,durationSeconds=duration,samples=samples,meanCPU=statistics.mean(s['cpuUsage'] for s in samples),meanFPS=statistics.mean(s['activeFps'] for s in samples),meanRenderMs=statistics.mean(s['averageFrameRenderTime'] for s in samples),skippedFrames=samples[-1]['renderSkippedFrames']-before['renderSkippedFrames'],totalFrames=samples[-1]['renderTotalFrames']-before['renderTotalFrames'],memoryMiB=samples[-1]['memoryUsage'],allocationsBefore=warm['allocations'],allocationsAfter=after['allocations'],pipelineFailures=after['failures'],gpuCounterStatus='PASS' if sampler.returncode==0 else 'BLOCKED',gpuCounterLog=gpuLog)
   row['status']='PASS' if row['meanFPS']>59 and row['skippedFrames']==0 and row['pipelineFailures']==0 and row['allocationsBefore']==row['allocationsAfter'] else 'FAIL';rows.append(row);dump(a.out/'performance.json',dict(video=p.o.call('GetVideoSettings'),version=p.o.call('GetVersion'),pid=a.pid,rows=rows,note='CPU/GPU utilization and memory only; electrical power was not measured.'))
   p.shot(label);print({k:v for k,v in row.items() if k not in ('samples','gpuCounterLog')},flush=True)
 p.put(p.base);p.n.command('ui-save');p.o.close();return any(r['status']=='FAIL' for r in rows)
if __name__=='__main__':
 ap=argparse.ArgumentParser();ap.add_argument('bridge',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--pid',type=int,required=True);ap.add_argument('--gpu-script',type=Path,required=True);ap.add_argument('--dynamic',action='store_true');raise SystemExit(main(ap.parse_args()))
