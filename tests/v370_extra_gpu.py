"""Additional real GPU checks: transparent holes, near clipping, direct Z, cache, FX isolation."""
import argparse,copy,time
from pathlib import Path
from v370_probe import Probe,difference,dump

def main(a):
 p=Probe(a.bridge,a.out)
 m=copy.deepcopy(p.base);m.update(camera_x=0,camera_y=0,camera_z=-1500,camera_rx=0);m['layers']=[copy.deepcopy(p.layers[4]),copy.deepcopy(p.layers[2])];m['layers'][0]['z']=200;m['layers'][1].update(surface_role=0,parent_instance_id='',animation_space='world')
 p.put(m);im=p.shot('alpha-hole');pixel=im.getpixel((480,369));p.check('transparent actor gap preserves background color',pixel[2]>pixel[0]*2 and pixel[3]==255,pixel)
 one=copy.deepcopy(m);one['layers']=one['layers'][1:];p.put(one);before=p.n.command('v370-evaluate',time=0,motion=False)['ui']['surfaces'][0];im=p.shot('z-before');w0=im.getchannel('A').getbbox()[2]-im.getchannel('A').getbbox()[0]
 one['layers'][0]['z']=500;p.put(one);after=p.n.command('v370-evaluate',time=0,motion=False)['ui']['surfaces'][0];im=p.shot('z-after');w1=im.getchannel('A').getbbox()[2]-im.getchannel('A').getbbox()[0]
 p.check('pure Z preserves world XY size and naturally changes projection',before['position'][:2]==after['position'][:2] and before['width']==after['width'] and before['height']==after['height'] and .70<w1/w0<.8,dict(before=before,after=after,projectedWidths=[w0,w1]))
 near=copy.deepcopy(one);near.update(camera_z=-20);near['layers']=[copy.deepcopy(p.layers[3])];near['layers'][0]['ry']=75;p.put(near);im=p.shot('near-clip');p.check('GPU near-plane crossing preserves visible fragment',bool(im.getchannel('A').getbbox()))
 light=copy.deepcopy(p.base);light.update(fx_enabled=True,light_enabled=True,light_softness=0,light_size=0);p.put(light);shadow=p.shot('shadow-all')
 light['receiver_instances']=[dict(instance_id='floor')];p.put(light);floor=p.shot('shadow-floor-only');p.check('light receiver list independently controls wall and floor',difference(shadow,floor)>.1,difference(shadow,floor))
 light.pop('receiver_instances');p.put(light);cached=False;attempts=[]
 for i in range(4):
  before=p.n.get()['_metrics'];light['camera_x']=i*25;p.n.request(light);time.sleep(.08);after=p.n.get()['_metrics'];attempts.append([before['passes'],after['passes']]);cached|=before['passes']>0 and before['passes']==after['passes']
 p.check('camera-only edit reuses static light-space cache',cached,attempts)
 light['camera_x']=0;p.put(light);hard=p.shot('fx-caster-baseline');clean=copy.deepcopy(light);clean['shadows_enabled']=False;p.put(clean);noShadow=p.shot('fx-caster-no-global-shadow')
 optical=copy.deepcopy(light);optical['layers'][2]['fx_stack']=dict(attached=True,group_states=[dict(enabled=i==4) for i in range(13)],effects=[dict(id='FX05.5',enabled=True,strength=1,optics_revision=1,parameters=dict(mode=0,distance=15,radius=12,opacity=.8,angle=135,spread=0))]);p.put(optical);withFx=p.shot('fx-local-shadow-with-global')
 solo=copy.deepcopy(optical);solo['fx_enabled']=False;solo['light_enabled']=False;solo['layers']=solo['layers'][2:];solo['layers'][0].update(surface_role=0,parent_instance_id='',animation_space='world',x=0,y=50,z=400)
 p.put(solo);box=p.shot('fx-local-shadow-solo').getchannel('A').getbbox();region=(box[2]+3,110,650,305);signal=difference(hard.crop(region),noShadow.crop(region));changed=difference(hard.crop(region),withFx.crop(region))
 p.check('local FX shadow never becomes a global caster silhouette',signal>.1 and changed<.05,dict(region=region,globalShadowSignal=signal,globalChange=changed))
 p.put(light);p.n.command('ui-refresh');p.n.command('ui-save');p.shot('saved');dump(p.out/'expected.json',p.n.get());p.check('GPU extension has no pipeline failures',p.n.get()['_metrics']['failures']==0,p.n.get()['_metrics']);p.o.close();return any(c['status']=='FAIL' for c in p.checks)
if __name__=='__main__':
 ap=argparse.ArgumentParser();ap.add_argument('bridge',type=Path);ap.add_argument('out',type=Path);raise SystemExit(main(ap.parse_args()))
