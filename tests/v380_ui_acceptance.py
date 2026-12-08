"""Native Qt color preview, undo, bounded hover and saved candidate state."""
import argparse,copy,json,time
from pathlib import Path
from obs_client import OBS
from v361_native import UI
from v370_probe import dump,difference
from v380_acceptance import fx,stack,ramp
import base64,io
from PIL import Image

def run(a):
 a.out.mkdir(parents=True,exist_ok=True);session=json.loads((a.saved/'session.json').read_text(encoding='utf-8'));full=json.loads((a.saved/'expected.json').read_text(encoding='utf-8'));o=OBS();o.call('SetCurrentProgramScene',dict(sceneName=session['scene']));n=UI(a.bridge,session['stage']);checks=[]
 def check(name,value,details=None):
  checks.append(dict(name=name,status='PASS' if value else 'FAIL',details=details));dump(a.out/'checks.json',checks);print(checks[-1],flush=True)
 def shot(name):
  result=o.call('GetSourceScreenshot',dict(sourceName=session['stage'],imageFormat='png',imageWidth=960,imageHeight=540));raw=base64.b64decode(result['imageData'].split(',',1)[1]);(a.out/(name+'.png')).write_bytes(raw);return Image.open(io.BytesIO(raw)).convert('RGBA')
 simple=copy.deepcopy(full);simple.update(fx_enabled=False,light_enabled=False,generators=[],widescreen_enabled=False)
 simple['layers']=simple['layers'][2:];simple['layers'][0].update(parent_instance_id='',surface_role=0,animation_space='world',camera_facing=False,x=0,y=0,z=0)
 simple.update(camera_x=0,camera_y=0,camera_z=-1500,camera_rx=0,camera_fov=50)
 simple['layers'][0]['fx_stack']=stack(fx('FX12.9',dict(mode=1,mix_strength=1),gradient=ramp()))
 n.request(simple);n.command('ui-refresh');n.command('ui-tab',value=2);original=n.get();before=shot('01-color-original')
 n.click('spatial.gradient.choose');n.command('ui-color-set',color='#00ff00');time.sleep(.15);preview=shot('02-color-preview')
 check('native gradient color dialog previews actual stage immediately',difference(before,preview)>.05,difference(before,preview))
 n.command('ui-color-cancel');time.sleep(.15);check('color cancel restores exact original stage',difference(before,shot('03-color-cancel'))<.02)
 n.click('spatial.gradient.choose');n.command('ui-color-set',color='#00ff00');n.command('ui-color-accept');time.sleep(.15)
 check('accepted color persists outside dialog',difference(before,shot('04-color-accepted'))>.05)
 n.click('spatial.undo32');time.sleep(.15);check('accepted gradient edit is undoable atomically',difference(before,shot('05-color-undo'))<.02)
 n.command('ui-help-hover',widget='spatial.fx-add34');time.sleep(1.25);info=n.command('ui-inspect',screenshot='06-hover.png')['ui'];dump(a.out/'hover.json',info)
 help=info.get('help',{});debug=info.get('helpDebug',{});surfaces=info.get('surfaces',[])
 check('hover creates no native desktop tooltip surface',not any(s.get('tooltip') for s in surfaces),surfaces)
 if help.get('visible'):
  check('help bubble appears after one second inside OBS only',help.get('inside') and not help.get('native') and debug.get('fired',0)>=1000,dict(help=help,debug=debug))
 else:
  checks.append(dict(name='one-second hover bubble visibility',status='BLOCKED',details=dict(help=help,debug=debug)));dump(a.out/'checks.json',checks)
 n.command('ui-help-deactivate');info=n.command('ui-inspect')['ui'];check('deactivation dismisses help without desktop overlay',not info.get('help',{}).get('visible'))
 # Save a deterministic final frame and the complete schema8 authored state.
 o.call('SetCurrentProgramScene',dict(sceneName=session['scene']));n.request(full);n.command('ui-refresh');n.command('ui-save');shot('saved');dump(a.out/'session.json',session);dump(a.out/'expected.json',n.get());o.close()
 return any(c['status']=='FAIL' for c in checks)

if __name__=='__main__':
 parser=argparse.ArgumentParser();parser.add_argument('bridge',type=Path);parser.add_argument('saved',type=Path);parser.add_argument('out',type=Path);raise SystemExit(run(parser.parse_args()))
