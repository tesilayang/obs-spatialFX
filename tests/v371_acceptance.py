"""Installed OBS33 camera-facing and anchored geometry acceptance."""
import argparse,copy,json,math,shutil,time
from pathlib import Path
from v370_probe import Probe,dump,difference

def sub(a,b):return [x-y for x,y in zip(a,b)]
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def unit(a):return [x/math.sqrt(dot(a,a)) for x in a]
def cross(a,b):return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
def close(a,b,tol=1e-5):return max(abs(x-y) for x,y in zip(a,b))<tol
class FacingProbe(Probe):
 def __init__(self,bridge,out):self.bridge=bridge;super().__init__(bridge,out)
 def refresh(self,index=2):self.n.command('ui-refresh');self.n.combo('spatial.editor-object',index)
 def evaluated(self,sec=0):return self.n.command('v370-evaluate',time=sec)['ui']['surfaces']
 def run(self):
  base=copy.deepcopy(self.base);base['camera_rx']=0;base['camera_y']=-100;base['layers'][2].update(camera_facing=True,facing_pitch=True,facing_yaw=True,facing_roll=False)
  original=copy.deepcopy(base);original['layers'][2]['camera_facing']=False;original.update(camera_x=700,camera_y=-500);self.put(original);off=self.shot('facing-off');self.put({**base,'camera_x':700,'camera_y':-500});on=self.shot('facing-on')
  self.check('camera facing visibly changes actual OBS pixels',difference(off,on)>.1,difference(off,on))
  for i,pos in enumerate([(-700,-350,-1700),(700,-350,-1700),(0,-900,-1300),(900,50,-1500),(-100,300,-1800)]):
   m=copy.deepcopy(base);m.update(camera_x=pos[0],camera_y=pos[1],camera_z=pos[2]);self.put(m);s=self.evaluated()[2];c=s['corners'];normal=unit(cross(sub(c[1],c[0]),sub(c[2],c[0])));alignment=dot(normal,unit(sub(s['position'],pos)))
   self.check('translation '+str(i)+' faces final centre',alignment>1-1e-9,alignment);self.check('translation '+str(i)+' foot remains on floor',close(s['anchor'],s['contact']),s['anchor']);self.shot('translate-'+str(i))
  self.put(base);self.refresh();controls=self.n.inspect('facing-controls.png');dump(self.out/'controls.json',controls)
  face='spatial.camera-facing371';pitch='spatial.facing-pitch371';yaw='spatial.facing-yaw371';roll='spatial.facing-roll371'
  self.check('master is next to equal scale',abs(controls[face]['y']-controls['spatial.scale-lock32']['y'])<8)
  self.check('three separate axis checkboxes are visible',all(controls[x]['visible'] for x in (pitch,yaw,roll)))
  for mask in range(8):
   for name,on in [(pitch,bool(mask&1)),(yaw,bool(mask&2)),(roll,bool(mask&4))]:self.n.flag(name,on)
   layer=self.n.get()['layers'][2];self.check('native axis mask '+str(mask)+' persists',[layer['facing_pitch'],layer['facing_yaw'],layer['facing_roll']]==[bool(mask&1),bool(mask&2),bool(mask&4)])
  self.n.flag(pitch,True);self.n.flag(yaw,True);self.n.flag(roll,False)
  self.n.number('spatial.param32.rx',20);self.n.number('spatial.param32.ry',-15);s=self.evaluated()[2];c=s['corners'];alignment=dot(unit(cross(sub(c[1],c[0]),sub(c[2],c[0]))),unit(sub(s['position'],[base['camera_x'],base['camera_y'],base['camera_z']])))
  self.check('manual offsets tilt facing while foot stays pinned',alignment<.99 and close(s['anchor'],s['contact']),alignment);self.shot('facing-offsets')
  self.n.click('spatial.undo32');self.n.click('spatial.undo32');self.check('rotation offset undo restores original values',abs(self.n.get()['layers'][2]['rx'])<1e-6 and abs(self.n.get()['layers'][2]['ry'])<1e-6)
  self.n.flag(yaw,False);self.n.click('spatial.undo32');self.check('axis toggle undo restores yaw',self.n.get()['layers'][2]['facing_yaw']);self.n.click('spatial.redo32');self.check('axis toggle redo restores yaw off',not self.n.get()['layers'][2]['facing_yaw'])
  self.n.combo('spatial.editor-object',1);self.check('joined floor disables facing toggle',not self.n.inspect()[face]['enabled'])
  locked=copy.deepcopy(base);locked['layers'][2]['animation_locked']=True;self.put(locked);self.refresh();self.check('object lock disables facing controls',not self.n.inspect()[face]['enabled'])
  # Two independent floors, camera movement, authored offsets, and layer sizes.
  multi=copy.deepcopy(base);floor=copy.deepcopy(multi['layers'][1]);floor.update(instance_id='floor-b',parent_instance_id='',x=850,y=350,z=200,rx=-90,ry=25,rz=5);actor=copy.deepcopy(multi['layers'][2]);actor.update(instance_id='actor-b',parent_instance_id='floor-b',x=0,y=-50,z=0,sx=.65,sy=.65);multi['layers'] += [floor,actor];multi['camera_x']=400;self.put(multi)
  ss=self.evaluated();self.check('two inserts retain distinct floor contacts',close(ss[2]['anchor'],ss[2]['contact']) and not close(ss[4]['anchor'],ss[4]['contact']) and not close(ss[2]['contact'],ss[4]['contact']))
  self.shot('two-floors');self.refresh(4);self.n.inspect('two-floors-ui.png')
  # Shared lighting reads the same final facing geometry.
  light=copy.deepcopy(base);light.update(fx_enabled=True,light_enabled=True,light_rim=.4,light_softness=35,camera_x=500);self.put(light);shadow=self.shot('facing-soft-shadow');no=copy.deepcopy(light);no['shadows_enabled']=False;self.put(no);clean=self.shot('facing-no-shadow');self.check('facing surface participates in real shadow rendering',difference(shadow,clean)>.05,difference(shadow,clean))
  self.put(light);self.check('render pipeline has no failures',self.n.get()['_metrics']['failures']==0,self.n.get()['_metrics'])
  self.refresh();self.n.command('ui-save');dump(self.out/'expected.json',self.n.get());self.shot('saved');self.n.inspect('final-ui.png');self.o.close()
if __name__=='__main__':
 a=argparse.ArgumentParser();a.add_argument('bridge',type=Path);a.add_argument('out',type=Path);args=a.parse_args();p=FacingProbe(args.bridge,args.out);p.run();raise SystemExit(any(x['status']=='FAIL' for x in p.checks))
