"""Installed OBS v3.8 scoped 1080p60 measurements; no GPU counter polling."""
import argparse,copy,statistics,time
from pathlib import Path
from v380_acceptance import Acceptance,fx,stack,generator,ramp,track,dump

def run(a):
 p=Acceptance(a.bridge,a.out);rows=[]
 base=copy.deepcopy(p.base);base['loop']=True
 base['layers'][2]['animation']=[track('x',[(0,-250),(3,250),(6,-250)])]
 groups=['baseline','normal-spot-beam','particles512','echo3','echo8','echo32']
 for label in groups:
  m=copy.deepcopy(base)
  if label=='normal-spot-beam':
   m.update(fx_enabled=True,light_enabled=True,light_type=2,light_x=-380,light_y=-400,light_z=-600,light_ambient=.15,light_intensity=1.6,light_target_enabled=True,light_target_instance='actor',light_cone_x=55,light_cone_y=35,light_cone_linked=False,light_beam_enabled=True,light_beam_density=.15,light_beam_length=2400)
   for l in m['layers']:l.update(material_enabled=True,material_strength=1.5,material_smoothing=4)
  if label=='particles512':m['generators']=[generator('sakura',parameters={'count':512,'size':48})]
  if label.startswith('echo'):
   count=int(label[4:]);m['layers']=[]
   for i in range(4 if count==32 else 1):
    l=copy.deepcopy(base['layers'][2]);l.update(instance_id='echo-perf-'+str(i),parent_instance_id='',surface_role=0,animation_space='world',x=0,y=(i-1.5)*130 if count==32 else 0,z=i*120,sx=.8,sy=.8)
    l['animation']=[track('x',[(0,-400),(3,400),(6,-400)])]
    l['fx_stack']=stack(fx('FX01.7',dict(mode=0,count=min(count,8),spacing=6,ratio=100,tint=1,fade=.8,soften=.15,blend_mode=0),gradient=ramp()))
    m['layers'].append(l)
  p.put(m,playing=True);print('WARM '+label,flush=True);time.sleep(10)
  p.shot(label+'-start');warm=p.n.get()['_metrics'];before=p.o.call('GetStats');start=time.monotonic();samples=[]
  print('START '+label,flush=True)
  while time.monotonic()-start<a.seconds:
   time.sleep(1);samples.append(p.o.call('GetStats'))
  elapsed=time.monotonic()-start;state=p.n.get();metrics=state['_metrics'];p.shot(label+'-end')
  row=dict(name=label,seconds=elapsed,layers=len(m['layers']),samples=samples,meanCPU=statistics.mean(s['cpuUsage'] for s in samples),meanFPS=statistics.mean(s['activeFps'] for s in samples),meanRenderMs=statistics.mean(s['averageFrameRenderTime'] for s in samples),skipped=samples[-1]['renderSkippedFrames']-before['renderSkippedFrames'],rendered=samples[-1]['renderTotalFrames']-before['renderTotalFrames'],memoryMiB=samples[-1]['memoryUsage'],memoryStartMiB=before['memoryUsage'],allocationsBefore=warm['allocations'],allocationsAfter=metrics['allocations'],failures=metrics['failures'],stageRenderMs=metrics['renderMs'],gpuCounters='NOT RUN',powerMeasurement='NOT RUN')
  row['status']='PASS' if row['meanFPS']>59 and row['skipped']==0 and row['failures']==0 and row['allocationsBefore']==row['allocationsAfter'] else 'FAIL';rows.append(row)
  dump(a.out/'performance.json',dict(version=p.o.call('GetVersion'),video=p.o.call('GetVideoSettings'),rows=rows));print({k:v for k,v in row.items() if k!='samples'},flush=True)
 p.o.close();return any(r['status']=='FAIL' for r in rows)

if __name__=='__main__':
 parser=argparse.ArgumentParser();parser.add_argument('bridge',type=Path);parser.add_argument('out',type=Path);parser.add_argument('--seconds',type=int,default=60);raise SystemExit(run(parser.parse_args()))
