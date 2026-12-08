"""Save/reopen actual schema8 scene, comparing source and OBS scene composition."""
import argparse,base64,copy,io,json,time
from pathlib import Path
from PIL import Image
from obs_client import OBS
from v361_native import UI
from v370_probe import dump,difference

def stable(v):
 v=copy.deepcopy(v)
 for key in ['_metrics','play_token','timeline_position','timeline_position_us','playing','timeline_preview','animation_duration']:v.pop(key,None)
 return v

def run(a):
 a.out.mkdir(parents=True,exist_ok=True);session=json.loads((a.saved/'session.json').read_text(encoding='utf-8'));expected=json.loads((a.saved/'expected.json').read_text(encoding='utf-8'));o=OBS();o.call('SetCurrentProgramScene',dict(sceneName=session['scene']));time.sleep(.4);n=UI(a.bridge,session['stage']);checks=[]
 def shot(source,name):
  r=o.call('GetSourceScreenshot',dict(sourceName=source,imageFormat='png',imageWidth=960,imageHeight=540));raw=base64.b64decode(r['imageData'].split(',',1)[1]);(a.out/(name+'.png')).write_bytes(raw);return Image.open(io.BytesIO(raw)).convert('RGBA')
 def check(name,value,details=None):
  checks.append(dict(name=name,status='PASS' if value else 'FAIL',details=details));dump(a.out/'checks.json',checks);print(checks[-1],flush=True)
 if a.save:
  expected.update(playing=False,timeline_preview=True,timeline_position_us='0');n.request(expected);n.command('ui-refresh');n.command('ui-save');time.sleep(.2)
  dump(a.out/'expected.json',n.get());dump(a.out/'session.json',session);shot(session['stage'],'saved');o.close();return False
 state=n.get();dump(a.out/'actual.json',state)
 check('schema8 material, spot, generator, gradient and tracks reopen unchanged',state['schema_version']==8 and stable(state)==stable(expected))
 source=shot(session['stage'],'reopened-stage');delta=difference(source,Image.open(a.saved/'saved.png'));check('saved source frame reopens unchanged',delta<.02,delta)
 delta=difference(source,shot(session['scene'],'reopened-scene'));check('native OBS scene compositor includes the actual stage output',delta<.02,delta)
 check('restarted render pipeline has no failures',state['_metrics']['failures']==0,state['_metrics']);n.command('ui-refresh');n.command('ui-inspect',screenshot='restarted-main.png',wholeWindow=True);o.close();return any(c['status']=='FAIL' for c in checks)

if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('bridge',type=Path);p.add_argument('saved',type=Path);p.add_argument('out',type=Path);p.add_argument('--save',action='store_true');raise SystemExit(run(p.parse_args()))
