"""Real OBS source changes verify owner priority using actual historical pixels."""
import argparse,copy,time
from pathlib import Path
from PIL import Image
from v380_acceptance import Acceptance,fx,stack,track,dump

def run(a):
 p=Acceptance(a.bridge,a.out);old=a.out/'old-blue.png';current=a.out/'current-half-red.png'
 Image.new('RGBA',(300,600),(0,0,255,255)).save(old);Image.new('RGBA',(300,600),(255,0,0,128)).save(current)
 source=next(s for s in p.o.call('GetInputList')['inputs'] if s['inputUuid']==p.layers[2]['uuid'])['inputName']
 for label,start,end in [('old-nearer',-400,400),('old-farther',400,-400)]:
  p.o.call('SetInputSettings',dict(inputName=source,inputSettings={'file':str(old.resolve())},overlay=True));time.sleep(.12)
  m=copy.deepcopy(p.base);m.update(camera_x=0,camera_y=0,camera_z=-1500,camera_rx=0,camera_fov=50,loop=False)
  m['layers']=[copy.deepcopy(p.layers[2])];l=m['layers'][0];l.update(parent_instance_id='',surface_role=0,animation_space='world',x=0,y=0,z=start)
  l['animation']=[track('z',[(0,start),(.25,start),(.55,end),(8,end)])]
  p.put(m)
  blue=p.shot(label+'-source-ready').getpixel((480,270))
  p.check(label+' begins with opaque blue source',blue==(0,0,255,255),blue)
  # Store exactly one blue pose. The previous probe allowed a second, red
  # snapshot at 0.5 seconds, which legitimately attenuated the blue to 59.
  l['fx_stack']=stack(fx('FX01.7',dict(mode=0,count=1,spacing=60,ratio=400,
                                      decay=.75,tint=0,fade=1,soften=0,blend_mode=0)))
  p.put(m,playing=True)
  p.o.call('SetInputSettings',dict(inputName=source,inputSettings={'file':str(current.resolve())},overlay=True))
  time.sleep(.65)
  pixels=[]
  for index in range(3):
   pixels.append(p.shot(label if index==0 else label+'-'+str(index)).getpixel((480,270)))
   time.sleep(.06)
  # 0.5 red over 0.75 blue gives premultiplied (.5,0,.375,.875).
  expected=(128,0,95,223)
  p.check(label+' preserves half-transparent current red over one historical blue',
          all(all(abs(c-e)<=3 for c,e in zip(pixel,expected)) for pixel in pixels),
          dict(pixels=pixels,expected=expected,metrics=p.n.get()['_metrics']))
 p.check('dynamic historical source test has no pipeline failures',p.n.get()['_metrics']['failures']==0);p.o.close()
 return any(c['status']=='FAIL' for c in p.checks)

if __name__=='__main__':
 parser=argparse.ArgumentParser();parser.add_argument('bridge',type=Path);parser.add_argument('out',type=Path);raise SystemExit(run(parser.parse_args()))
