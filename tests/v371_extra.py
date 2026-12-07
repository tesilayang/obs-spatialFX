"""Animation, scene-package fields and native UI evidence for camera facing."""
import argparse,copy,json,time
from pathlib import Path
from obs_client import OBS
from v361_native import UI
from v370_probe import dump
from v370_persistence import track,stage_entry
from v371_acceptance import sub,cross,unit,dot,close

def main(a):
 a.out.mkdir(parents=True,exist_ok=True);session=json.loads((a.saved/'session.json').read_text(encoding='utf-8'));base=json.loads((a.saved/'expected.json').read_text(encoding='utf-8'));o=OBS();o.call('SetCurrentProgramScene',dict(sceneName=session['scene']));n=UI(a.bridge,session['stage']);checks=[]
 def check(name,value,detail=None):checks.append(dict(name=name,status='PASS' if value else 'FAIL',details=detail));dump(a.out/'checks.json',checks);print(checks[-1],flush=True)
 animated=copy.deepcopy(base);animated['animation']=[track('x',[(0,-700),(3,700)]),track('y',[(0,-450),(3,0)])];animated['layers'][2]['animation']=[track('ry',[(0,0),(3,15)]),track('sx',[(0,1),(3,.7)]),track('sy',[(0,1),(3,.7)])]
 n.request(animated);allFrames={}
 for sec in [0,1,2,3,1,0]:
  s=n.command('v370-evaluate',time=sec)['ui']['surfaces'][2];check('animated anchor stays on board at '+str(sec),close(s['anchor'],s['contact']))
  if sec in allFrames:check('random seek repeats exact final geometry at '+str(sec),s==allFrames[sec])
  allFrames[sec]=s
 check('rotation and camera tracks change facing over time',not close(allFrames[0]['corners'][0],allFrames[3]['corners'][0]))
 rear=copy.deepcopy(base);rear.update(camera_x=0,camera_y=50,camera_z=1800,camera_rx=0,camera_ry=180,camera_rz=25);rear['layers'][2].update(facing_pitch=False,facing_yaw=True,facing_roll=True);n.request(rear);s=n.command('v370-evaluate',time=0)['ui']['surfaces'][2];c=s['corners'];normal=unit(cross(sub(c[1],c[0]),sub(c[2],c[0])));check('rear camera yaw plus roll preserves heading with pitch off',normal[2]<-.99,normal)
 n.request(base);n.command('ui-refresh');n.combo('spatial.editor-object',2);n.command('ui-scroll',widget='spatial.editor-scroll33',target='spatial.camera-facing371');n.inspect('facing-parameter-panel.png')
 # Copy/paste layer carries flags but gets a fresh identity.
 n.command('ui-context',row=4,menuAction='spatial.copy-layer364');n.command('ui-context',row=4,menuAction='spatial.paste-layer364');copyState=n.get();check('native layer copy preserves independent facing flags',len(copyState['layers'])==4 and copyState['layers'][-1]['camera_facing'] and copyState['layers'][-1]['instance_id']!=copyState['layers'][2]['instance_id'])
 n.click('spatial.undo32');check('native duplicate undo is atomic',len(n.get()['layers'])==3)
 for packaged in [False,True]:
  o.call('SetCurrentProgramScene',dict(sceneName=session['scene']));n.request(base);n.command('ui-refresh');r=n.command('project-roundtrip',package=packaged)['ui'];before=stage_entry(r['original'])['settings'];after=stage_entry(r['restored'])['settings'];dump(a.out/('package.json' if packaged else 'json.json'),r)
  keys=['camera_facing','facing_pitch','facing_yaw','facing_roll'];check(('ZIP' if packaged else 'JSON')+' restores each camera-facing flag',all([x.get(k) for k in keys]==[y.get(k) for k in keys] for x,y in zip(before['layers'],after['layers'])))
 o.call('SetCurrentProgramScene',dict(sceneName=session['scene']));n.request(base);n.command('ui-refresh');n.combo('spatial.editor-object',2);n.command('ui-scroll',widget='spatial.editor-scroll33',target='spatial.camera-facing371');n.inspect('final-parameter-panel.png');n.command('ui-save');o.close();return any(x['status']=='FAIL' for x in checks)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('bridge',type=Path);p.add_argument('saved',type=Path);p.add_argument('out',type=Path);raise SystemExit(main(p.parse_args()))
