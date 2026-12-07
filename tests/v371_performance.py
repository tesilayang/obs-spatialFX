"""Scoped 1080p60 baseline/facing comparison, 32 layers and animated camera."""
import argparse,copy,json,statistics,subprocess,time
from pathlib import Path
from v370_probe import Probe,dump,difference
from v370_persistence import track

def main(a):
 p=Probe(a.bridge,a.out);rows=[];base=copy.deepcopy(p.base);base['layers']=copy.deepcopy(base['layers'][:2]);base['camera_rx']=-10;base['animation']=[track('x',[(0,-450),(3,450),(6,-450)])];base['loop']=True
 for i in range(a.layers-2):
  l=copy.deepcopy(p.layers[2]);l.update(instance_id='facing-perf-'+str(i),surface_role=6,parent_instance_id='floor',animation_space='floor_local',x=(i%6-2.5)*155,z=(i//6-2)*130,sx=.45,sy=.45,camera_facing=True,facing_pitch=True,facing_yaw=True,facing_roll=True);base['layers'].append(l)
 groups=[('baseline',False,0),('facing',True,0),('facing-four-soft-lights',True,4)]
 if a.pressure_only:groups=[('facing-four-soft-lights',True,4)]
 for label,on,lights in groups:
  m=copy.deepcopy(base)
  for l in m['layers'][2:]:l['camera_facing']=on
  m.update(fx_enabled=bool(lights),light_enabled=bool(lights),light_softness=35,light_rim=.2,loop=True)
  if lights:
   m['extra_lights']=[dict(schema_version=7,light_instance_id='facing-light-'+str(i),light_present=True,light_enabled=True,light_x=-300+i*300,light_y=-400,light_z=-400+i*150,light_range=5000,light_intensity=.4,light_ambient=.15,light_size=0,light_softness=35,light_rim=0,shadows_enabled=True) for i in range(3)]
  p.put(m,playing=True);time.sleep(3);frame=p.shot(label+'-motion-a');time.sleep(1.1);motionDelta=difference(frame,p.shot(label+'-motion-b'));warm=p.n.get()['_metrics'];before=p.o.call('GetStats');start=time.monotonic();samples=[];counter=a.out/('gpu-'+label+'.json')
  gpu=None if a.no_gpu_counters else subprocess.Popen(['powershell','-NoProfile','-File','tests/v370_gpu_sample.ps1','-Output',str(counter.resolve()),'-ProcessId',str(a.pid),'-Seconds','60'],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
  print('START '+label,flush=True)
  while time.monotonic()-start<60:time.sleep(1);samples.append(p.o.call('GetStats'))
  gpuLog=gpu.communicate(timeout=30)[0].decode(errors='replace') if gpu else 'Windows GPU counter sampling disabled for isolation';after=p.n.get();metrics=after['_metrics'];row=dict(name=label,seconds=time.monotonic()-start,layers=a.layers,lights=lights,facing=on,samples=samples,meanCPU=statistics.mean(s['cpuUsage'] for s in samples),meanFPS=statistics.mean(s['activeFps'] for s in samples),meanRenderMs=statistics.mean(s['averageFrameRenderTime'] for s in samples),skipped=samples[-1]['renderSkippedFrames']-before['renderSkippedFrames'],memoryMiB=samples[-1]['memoryUsage'],allocationsBefore=warm['allocations'],allocationsAfter=metrics['allocations'],failures=metrics['failures'],cameraPosition=after.get('timeline_position_us'),gpuStatus=('PASS' if gpu.returncode==0 else 'BLOCKED') if gpu else 'NOT RUN',gpuLog=gpuLog)
  row['cameraMotionPixelDelta']=motionDelta;row['status']='PASS' if row['meanFPS']>59 and row['skipped']==0 and row['failures']==0 and row['allocationsBefore']==row['allocationsAfter'] and motionDelta>.1 else 'FAIL';rows.append(row);dump(a.out/'performance.json',dict(version=p.o.call('GetVersion'),video=p.o.call('GetVideoSettings'),pid=a.pid,rows=rows));p.shot(label);print({k:v for k,v in row.items() if k not in ['samples','gpuLog']},flush=True)
 p.o.close();return any(x['status']=='FAIL' for x in rows)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('bridge',type=Path);p.add_argument('out',type=Path);p.add_argument('--pid',type=int,required=True);p.add_argument('--layers',type=int,default=32,choices=[6,16,32]);p.add_argument('--pressure-only',action='store_true');p.add_argument('--no-gpu-counters',action='store_true');raise SystemExit(main(p.parse_args()))
