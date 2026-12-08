"""Related installed-payload animation, independent instances and persistence."""
import argparse,copy,time
from pathlib import Path
from v380_acceptance import Acceptance,fx,stack,generator,ramp,track,dump,difference
from v370_persistence import stage_entry

def channels(value):
 return sorted((c['parameter'],c['enabled'],[(k['time_us'],k['value'],k.get('mode',0)) for k in c['keys']]) for c in value)

def generator_fields(g):
 return {k:g.get(k) for k in ['type','x','y','z','rx','ry','rz','sx','sy','width','height','opacity','count','size','colorR','colorG','colorB','side','frontRatio']},channels(g['animation'])

def run(a):
 p=Acceptance(a.bridge,a.out);m=copy.deepcopy(p.base)
 m.update(camera_x=0,camera_y=0,camera_z=-1500,camera_rx=0,camera_fov=50)
 m['layers']=[copy.deepcopy(p.layers[2])];l=m['layers'][0]
 l.update(parent_instance_id='',surface_role=0,animation_space='world',x=0,y=0,z=0)
 # Two independent instances of the same shader, then exact save roundtrip.
 f=fx('FX12.9',dict(mode=0,mix_strength=.5),color={'r':1,'g':0,'b':0});f['instance_id']='overlay-a'
 second=copy.deepcopy(f);second.update(instance_id='overlay-b',color={'r':0,'g':0,'b':1})
 l['fx_stack']=stack(f,second);p.put(m);both=p.shot('01-two-overlays')
 one=copy.deepcopy(m);one['layers'][0]['fx_stack']['effects'][1]['enabled']=False;p.put(one)
 p.check('duplicate processor instances independently affect pixels',difference(both,p.shot('02-one-overlay'))>.05)
 p.put(m);state=p.n.get();p.check('duplicate processor identities remain distinct', [v['instance_id'] for v in state['layers'][0]['fx_stack']['effects']]==['overlay-a','overlay-b'])
 # Animate a stable gradient stop, generator numeric field, and stage geometry.
 colors=fx('FX12.9',dict(mode=1,mix_strength=1,angle=0),gradient=ramp());colors['animation']=[track('stop.0.r',[(0,1),(2,0)]),track('stop.0.b',[(0,0),(2,1)])]
 animated=copy.deepcopy(m);animated['layers'][0]['fx_stack']=stack(colors)
 p.put(animated,sec=0);start=p.shot('03-stop-start');p.put(animated,sec=2)
 p.check('gradient stop keyframe changes actual pixels',difference(start,p.shot('04-stop-end'))>.05)
 g=generator('sakura',parameters={'speed':0,'wind':0,'sway':0});g['animation']=[track('opacity',[(0,0),(2,1)])]
 animated['generators']=[g];p.put(animated,sec=0);start=p.shot('05-generator-key-start');p.put(animated,sec=2)
 p.check('generator keyframe changes actual pixels',difference(start,p.shot('06-generator-key-end'))>.05)
 animated.update(widescreen_enabled=True,widescreen_progress=0,composite={'animation':[track('widescreenProgress',[(0,0),(2,1)])]})
 p.put(animated,sec=0);start=p.shot('07-bar-key-start');p.put(animated,sec=2);end=p.shot('08-bar-key-end')
 p.check('stage black-bar keyframe changes actual cover',start.getpixel((480,10))[3]==0 and end.getpixel((480,10))==(0,0,0,255))
 # Material and spot parameters on an inserted, camera-facing layer.
 full=copy.deepcopy(p.base);full.update(fx_enabled=True,light_enabled=True,light_type=2,light_cone_linked=False,light_target_enabled=True,light_target_instance='actor',light_x=-380,light_y=-400,light_z=-600,light_ambient=.15,light_intensity=1.6)
 full['light_animation']={'animation':[track('coneX',[(0,12),(2,70)])]}
 full['layers'][2].update(camera_facing=True,facing_pitch=True,facing_yaw=True,material_enabled=True,material_strength=1.8,crop_left=5,crop_right=5)
 full['layers'][2]['fx_stack']=stack(colors);full['generators']=[g];full.update(widescreen_enabled=True,widescreen_progress=.4)
 p.put(full,sec=0);start=p.shot('09-spot-key-start');p.put(full,sec=2);end=p.shot('10-spot-key-end')
 p.check('spot keyframe and material combination changes rendered output',difference(start,end)>.05,difference(start,end))
 surface=p.n.command('v370-evaluate',time=2)['ui']['surfaces'][2]
 p.check('new material preserves camera-facing inserted anchor',max(abs(x-y) for x,y in zip(surface['anchor'],surface['contact']))<1e-4)
 for packaged in (False,True):
  p.o.call('SetCurrentProgramScene',dict(sceneName=p.scene));p.put(full);p.n.command('ui-refresh')
  r=p.n.command('project-roundtrip',package=packaged)['ui'];dump(a.out/('package.json' if packaged else 'json.json'),r)
  before=stage_entry(r['original'])['settings'];after=stage_entry(r['restored'])['settings'];name='ZIP' if packaged else 'JSON'
  keys=['schema_version','widescreen_enabled','widescreen_progress','light_type','light_cone_linked']
  same=all(before.get(k)==after.get(k) for k in keys) and generator_fields(before['generators'][0])==generator_fields(after['generators'][0]) and channels(before['light_animation']['animation'])==channels(after['light_animation']['animation'])
  p.check(name+' restores new scene fields and numeric tracks',same)
  p.check(name+' remaps generator and spotlight target to restored actor',after['generators'][0]['target_instance_id']==after['layers'][2]['instance_id']==after['light_target_instance'])
  x,y=before['layers'][2],after['layers'][2];keys=['material_enabled','material_strength','camera_facing']
  p.check(name+' restores material and assembly constraint',all(x.get(k)==y.get(k) for k in keys) and y['parent_instance_id']==after['layers'][1]['instance_id'])
  first=x['fx_stack']['effects'];second=y['fx_stack']['effects']
  p.check(name+' retains processor id, gradient and animated stop paths',len(first)==len(second)==1 and first[0]['id']==second[0]['id']=='FX12.9' and first[0]['gradient']==second[0]['gradient'] and channels(first[0]['animation'])==channels(second[0]['animation']))
 p.o.call('SetCurrentProgramScene',dict(sceneName=p.scene));p.put(full);p.n.command('ui-refresh');p.n.command('ui-tab',value=2)
 # Use actual parameter identity, perform color preview/cancel through Qt.
 p.n.inspect('11-final-fx-ui.png');p.n.command('ui-save');saved=p.n.get();dump(a.out/'expected.json',saved)
 p.check('related final state has no GPU pipeline failures',saved['_metrics']['failures']==0,saved['_metrics']);p.o.close()
 return any(c['status']=='FAIL' for c in p.checks)

if __name__=='__main__':
 parser=argparse.ArgumentParser();parser.add_argument('bridge',type=Path);parser.add_argument('out',type=Path);raise SystemExit(run(parser.parse_args()))
