"""Reopen actual saved scene and compare source plus scene compositor output."""
import argparse,base64,copy,io,json,time
from pathlib import Path
from PIL import Image
from obs_client import OBS
from v361_native import UI
from v370_probe import dump,difference
def stable(value):
 value=copy.deepcopy(value)
 for k in ('_metrics','play_token','timeline_position','timeline_position_us','playing','timeline_preview','animation_duration'):value.pop(k,None)
 return value
def main(a):
 a.out.mkdir(parents=True,exist_ok=True);session=json.loads((a.saved/'session.json').read_text(encoding='utf-8-sig'));expected=json.loads((a.saved/'expected.json').read_text(encoding='utf-8-sig'));o=OBS();o.call('SetCurrentProgramScene',dict(sceneName=session['scene']));time.sleep(.6);n=UI(a.bridge,session['stage']);state=n.get();checks=[]
 def check(name,ok,details=None):checks.append(dict(name=name,status='PASS' if ok else 'FAIL',details=details));dump(a.out/'checks.json',checks);print(checks[-1],flush=True)
 check('saved schema7 world assembly reopens unchanged',stable(state)==stable(expected));dump(a.out/'actual.json',state)
 def shot(source,name):
  data=o.call('GetSourceScreenshot',dict(sourceName=source,imageFormat='png',imageWidth=960,imageHeight=540));raw=base64.b64decode(data['imageData'].split(',',1)[1]);(a.out/(name+'.png')).write_bytes(raw);return Image.open(io.BytesIO(raw)).convert('RGBA')
 source=shot(session['stage'],'reopened-stage');check('saved stage frame reopens unchanged',difference(source,Image.open(a.saved/'saved.png'))<.02,difference(source,Image.open(a.saved/'saved.png')))
 scene=shot(session['scene'],'reopened-scene');check('native OBS scene compositor includes actual stage output',difference(source,scene)<.02,difference(source,scene))
 check('restarted shader pipeline reports no failures',state['_metrics']['failures']==0,state['_metrics']);n.command('ui-refresh');n.command('ui-inspect',screenshot='restarted-main.png',wholeWindow=True);o.close();return any(c['status']=='FAIL' for c in checks)
if __name__=='__main__':
 ap=argparse.ArgumentParser();ap.add_argument('bridge',type=Path);ap.add_argument('saved',type=Path);ap.add_argument('out',type=Path);raise SystemExit(main(ap.parse_args()))
