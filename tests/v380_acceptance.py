"""Scoped real OBS 33.0.1 installed-payload acceptance. QA-only."""
import argparse,copy,json,time,statistics
from pathlib import Path
from PIL import ImageStat,ImageChops
from v370_probe import Probe,dump,difference
from v370_persistence import track

GROUPS={'FX06.0':4,'FX12.9':6,'FX15.0':10,'FX15.1':10,'FX01.7':7,'FX14.0':7,'FX05.4':3,'FX02.3':1}
def fx(processor,parameters=None,**extra):
 return dict(id=processor,instance_id=processor,enabled=True,strength=1,parameters=parameters or {},**extra)
def stack(*effects):
 return dict(attached=True,catalog_revision=380,group_states=[{'enabled':any(GROUPS.get(e['id'])==g for e in effects)} for g in range(1,11)],effects=list(effects))
def ramp():return {'stops':[dict(id=str(n),position=n/3,r=c[0],g=c[1],b=c[2],alpha=1) for n,c in enumerate([(1,.05,.1),(1,.8,.03),(.05,1,.6),(.2,.2,1)])]}
def generator(kind='sakura',**extra):
 values=dict(x=0,y=0,z=0,rx=0,ry=0,rz=0,sx=1,sy=1,width=1500,height=1000,frontRatio=.5,opacity=1,colorR=1,colorG=.4,colorB=.6,color2R=.2,color2G=.8,color2B=1,count=160,size=28,length=70,seed=12,speed=100,wind=20,sway=40,tumble=2,spin=1,softness=.2,depthScale=.4,twinkle=.6,lifetime=3,gravity=100,detail=4,brightness=1,turbulence=.65,density=1,wave=.5)
 values.update(extra.pop('parameters',{}));return dict(id='generator-'+kind,label=kind,type=kind,enabled=True,side=2,target_instance_id='actor',**values,**extra)

class Acceptance(Probe):
 def __init__(self,bridge,out):
  super().__init__(bridge,out);self.base['schema_version']=8
 def run(self):
  self.put(self.base);state=self.n.get();self.check('installed runtime is OBS33.0.1',self.o.call('GetVersion')['obsVersion']=='33.0.1')
  self.check('schema8 loads without document error',state['schema_version']==8 and not state.get('document_error'),state.get('document_error'))
  baseline=self.shot('01-original-unlit');self.check('default stage outputs original imported surfaces',sum(ImageStat.Stat(baseline.convert('RGB')).mean)>20)
  lit=copy.deepcopy(self.base);lit.update(fx_enabled=True,light_enabled=True,light_ambient=.15,light_intensity=1.6,light_x=-380,light_y=-300,light_z=-600,shadows_enabled=False)
  self.put(lit);flat=self.shot('02-flat-light');normal=copy.deepcopy(lit);normal['layers'][2].update(material_enabled=True,material_strength=2,material_detail=1.5,material_smoothing=4,material_roughness=.45,material_specular=.7)
  self.put(normal);rounded=self.shot('03-auto-normal');delta=difference(flat,rounded);self.check('automatic normal visibly changes surface lighting',delta>.03,delta)
  reverse=copy.deepcopy(normal);reverse['layers'][2]['sx']=-1;self.put(reverse);self.shot('04-mirrored-material');self.check('mirrored material remains renderable',self.n.get()['_metrics']['failures']==0)
  self.put(normal);self.n.command('ui-refresh');self.n.combo('spatial.editor-object',2);self.n.click('spatial.material380.fold');controls=self.n.inspect('05-material-ui.png');self.check('native material inspector is present','spatial.material380.enabled' in controls)
  spot=copy.deepcopy(normal);spot.update(light_type=2,light_x=-400,light_y=-350,light_z=-700,light_target_enabled=True,light_target_instance='actor',light_cone_linked=False,light_cone_x=55,light_cone_y=18,light_cone_softness=.3,light_ambient=.05,light_intensity=2)
  self.put(spot);horizontal=self.shot('06-elliptical-spot');other=copy.deepcopy(spot);other['light_cone_x']=18;other['light_cone_y']=55;self.put(other);vertical=self.shot('07-spot-axes');self.check('spot horizontal and vertical angles are independent',difference(horizontal,vertical)>.03,difference(horizontal,vertical))
  beam=copy.deepcopy(spot);beam.update(light_beam_enabled=True,light_beam_density=.65,light_beam_length=2400);self.put(beam);beamon=self.shot('08-visible-light-path');self.check('visible light path changes actual scene',difference(horizontal,beamon)>.03,difference(horizontal,beamon))
  self.n.command('ui-refresh');self.n.inspect('09-spot-ui.png')
  target=copy.deepcopy(self.base);target.update(camera_x=0,camera_y=0,camera_z=-1500,camera_rx=0,camera_fov=50);target['layers']=[copy.deepcopy(self.layers[2])];target['layers'][0].update(parent_instance_id='',surface_role=0,animation_space='world',x=0,y=0,z=0)
  self.put(target);raw=self.shot('10-local-original')
  gradient=copy.deepcopy(target);gradient['layers'][0]['fx_stack']=stack(fx('FX12.9',dict(mode=1,center_x=.5,center_y=.5,scale=1,softness=1,reverse=0,angle=0,scale_x=1,scale_y=1,blend_mode=0,mix_strength=1),gradient=ramp()))
  self.put(gradient);colors=self.shot('11-four-color-overlay');self.check('four-stop overlay changes actual source',difference(raw,colors)>.3,difference(raw,colors))
  outline=copy.deepcopy(target);outline['layers'][0]['fx_stack']=stack(fx('FX06.0',dict(position=0,width=14,opacity=1,softness=.15,gradient_mode=1,center_x=.5,center_y=.5,angle=0,range=1,scale_x=1,scale_y=1,reverse=0),gradient=ramp()))
  self.put(outline);edges=self.shot('12-four-color-outline');self.check('four-stop outline changes source boundary',difference(raw,edges)>.02,difference(raw,edges))
  for style in (0,4,15,16,19,21):
   m=copy.deepcopy(target);m['layers'][0]['fx_stack']=stack(fx('FX15.0',dict(shape=style,progress=.5,reverse=0,detail=1,center_x=.5,center_y=.5,angle=0,feather=.01,grid_x=12,grid_y=8,direction=0)));self.put(m);frame=self.shot('13-mask-'+str(style));self.check('manual mask '+str(style)+' changes output without preset',difference(raw,frame)>.05,difference(raw,frame))
  m=copy.deepcopy(target);m['layers'][0]['fx_stack']=stack(fx('FX15.0',dict(progress=0)));self.put(m);hidden=self.shot('14-mask-hidden');self.check('manual mask zero hides selected subject',hidden.getchannel('A').getbbox() is None)
  m=copy.deepcopy(target);m['layers'][0]['fx_stack']=stack(fx('FX15.0',dict(progress=1)));self.put(m);self.check('manual mask one restores subject',difference(raw,self.shot('15-mask-restored'))<.01)
  bars=copy.deepcopy(target);bars.update(widescreen_enabled=True,widescreen_progress=0);self.put(bars);zero=self.shot('16-bars-zero');bars['widescreen_progress']=1;self.put(bars);full=self.shot('17-bars-full');self.check('black bars cover top and bottom at full progress',full.getpixel((480,10))==(0,0,0,255) and zero.getpixel((480,10))[3]==0)
  bars['widescreen_progress']=.5;self.put(bars);self.shot('18-bars-half')
  for kind in ('rain','snow','sakura','confetti','dust','ember','fireworks','fire','cloud','sea'):
   g=generator(kind);m=copy.deepcopy(target);m['generators']=[g];self.put(m,sec=.8);shot=self.shot('19-generator-'+kind);self.check('independent '+kind+' draws actual pixels',difference(raw,shot)>.005,difference(raw,shot))
  g=generator('sakura',parameters={'count':512,'size':45});m=copy.deepcopy(target);m['generators']=[g];g['side']=0;self.put(m,sec=.8);front=self.shot('20-particles-front');g['side']=1;self.put(m,sec=.8);back=self.shot('21-particles-back');self.check('target-front and target-back particles differ',difference(front,back)>.005,difference(front,back))
  standalone=copy.deepcopy(target);standalone['layers']=[];standalone['generators']=[generator('fire')];standalone['generators'][0]['target_instance_id']='';self.put(standalone,sec=.8);fire=self.shot('22-unbound-fire');self.check('fire draws on empty stage without source image',fire.getchannel('A').getbbox() is not None)
  echoes=copy.deepcopy(target);echoes['layers'][0]['animation']=[track('x',[(0,-500),(3,500),(6,-500)])];echoes['layers'][0]['fx_stack']=stack(fx('FX01.7',dict(mode=0,count=5,spacing=6,ratio=100,tint=1,fade=.8,soften=.15,blend_mode=0),color={'r':1,'g':1,'b':1},gradient=ramp()));echoes['loop']=True
  self.put(echoes,sec=0,playing=True);time.sleep(1.3);self.shot('23-colored-historical-echoes');self.check('colored historical mode runs without GPU failures',self.n.get()['_metrics']['failures']==0)
  hold=copy.deepcopy(echoes);hold['layers'][0]['fx_stack']=stack(fx('FX14.0',dict(fps=2,animation=1)));self.put(hold,sec=1.01);first=self.shot('24-held-a');self.put(hold,sec=1.20);same=self.shot('25-held-b');self.check('animation quantization shares selected local FPS',difference(first,same)<.02,difference(first,same));self.put(hold,sec=1.65);changed=self.shot('26-held-next');self.check('next local FPS tick advances subject',difference(first,changed)>.1,difference(first,changed))
  self.put(gradient);self.n.command('ui-refresh');self.n.command('ui-tab',value=2);self.n.inspect('27-fx-ui.png');self.n.command('ui-save');saved=self.n.get();dump(self.out/'expected.json',saved);self.check('final stage has no pipeline failures',saved['_metrics']['failures']==0,saved['_metrics']);dump(self.out/'version.json',{'obs':self.o.call('GetVersion'),'video':self.o.call('GetVideoSettings')});self.o.close()
if __name__=='__main__':
 a=argparse.ArgumentParser();a.add_argument('bridge',type=Path);a.add_argument('out',type=Path);args=a.parse_args();p=Acceptance(args.bridge,args.out);p.run();raise SystemExit(any(c['status']=='FAIL' for c in p.checks))
