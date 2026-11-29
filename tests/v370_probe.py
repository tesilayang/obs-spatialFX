"""Real OBS33 targeted world/occlusion/shadow acceptance (QA only)."""
import argparse,base64,copy,io,json,math,time,statistics
from pathlib import Path
from PIL import Image,ImageDraw,ImageChops,ImageStat
from obs_client import OBS
from v361_native import UI

def dump(path,v):path.write_text(json.dumps(v,ensure_ascii=False,indent=2),encoding='utf-8')
def difference(a,b):return sum(ImageStat.Stat(ImageChops.difference(a.convert('RGB'),b.convert('RGB'))).mean)
class Probe:
 def __init__(self,bridge,out):
  self.out=out;out.mkdir(parents=True,exist_ok=True);self.o=OBS();self.checks=[];stamp=str(time.time_ns());self.scene='V370 box '+stamp;self.stage='V370 stage '+stamp
  self.o.call('CreateScene',dict(sceneName=self.scene));self.o.call('SetCurrentProgramScene',dict(sceneName=self.scene));self.layers=[]
  for name,size in [('wall',(1200,700)),('floor',(1000,1000)),('actor',(300,600)),('red',(600,600)),('blue',(600,600))]:
   image=Image.new('RGBA',size,(0,0,0,0));d=ImageDraw.Draw(image)
   if name=='actor':
    d.ellipse((80,0,220,140),fill='#f7c8a0');d.rounded_rectangle((45,125,255,430),45,fill='#ed4382');d.rectangle((60,400,130,599),fill='#563c9d');d.rectangle((170,400,240,599),fill='#563c9d')
   else:
    color={'wall':'#c6d4e2','floor':'#95b3c7','red':'#e63333','blue':'#2266ee'}[name];d.rectangle((0,0,size[0],size[1]),fill=color)
    if name=='floor':
     for y in range(0,size[1],100):d.line((0,y,size[0],y),fill='#65869c',width=3)
     for x in range(0,size[0],100):d.line((x,0,x,size[1]),fill='#65869c',width=3)
   path=(out/(name+'.png')).resolve();image.save(path);label='V370 '+name+' '+stamp
   self.o.call('CreateInput',dict(sceneName=self.scene,inputName=label,inputKind='image_source',inputSettings={'file':str(path)},sceneItemEnabled=False))
   source=next(s for s in self.o.call('GetInputList')['inputs'] if s['inputName']==label)
   self.layers.append(dict(uuid=source['inputUuid'],instance_id=name,label=name,x=0,y=0,z=0,sx=1,sy=1,visible=True,enabled=True,opacity=1,receive_light=True,cast_shadow=True,receive_shadow=True,rim_light=False,import_width=size[0],import_height=size[1],surface_role=0,animation_space='world'))
  self.base=dict(schema_version=7,width=1920,height=1080,camera_x=0,camera_y=-250,camera_z=-1700,camera_rx=-10,camera_fov=40,fx_enabled=False,light_enabled=False,light_present=True,shadows_enabled=True,light_x=-450,light_y=-500,light_z=-500,light_intensity=1.8,light_range=5000,light_ambient=.7,light_softness=0,light_size=0,shadow_opacity=.85,light_rim=0,playing=False,timeline_preview=True,layers=self.layers[:3],animation=[],presets_geometries=[],presets_motion_blocks=[],presets_instances=[])
  self.base['layers'][0].update(z=900,surface_role=1)
  self.base['layers'][1].update(surface_role=2,parent_instance_id='wall',assembly_depth=1100,cover_texture=True)
  self.base['layers'][2].update(surface_role=6,parent_instance_id='floor',animation_space='floor_local',z=50,anchor_u=.5,anchor_v=1)
  self.o.call('CreateInput',dict(sceneName=self.scene,inputName=self.stage,inputKind='obs_spatial_fx_stage',inputSettings=self.base,sceneItemEnabled=True))
  self.n=UI(bridge,self.stage);time.sleep(1);self.n.command('ui-refresh');dump(out/'session.json',dict(scene=self.scene,stage=self.stage));self.put(self.base)
 def check(self,title,value,details=None):
  row=dict(name=title,status='PASS' if value else 'FAIL',details=details);self.checks.append(row);dump(self.out/'checks.json',self.checks);print(row,flush=True)
 def put(self,m,sec=0,playing=False):
  value=copy.deepcopy(m);value.update(playing=playing,timeline_preview=True,timeline_position_us=str(round(sec*1e6)),play_token=time.time_ns()//1000);self.n.request(value);time.sleep(.2)
 def shot(self,name):
  result=self.o.call('GetSourceScreenshot',dict(sourceName=self.stage,imageFormat='png',imageWidth=960,imageHeight=540));raw=base64.b64decode(result['imageData'].split(',',1)[1]);(self.out/(name+'.png')).write_bytes(raw);return Image.open(io.BytesIO(raw)).convert('RGBA')
 def run(self):
  s=self.n.get();self.check('schema7 accepted',s.get('schema_version')==7 and not s.get('document_error'),s.get('document_error'))
  unlit=self.shot('box-unlit');self.check('native rendered box',unlit.getchannel('A').getbbox() is not None and sum(ImageStat.Stat(unlit).mean[:3])>20)
  self.n.inspect('structure-ui.png')
  light=copy.deepcopy(self.base);light.update(fx_enabled=True,light_enabled=True)
  noShadow=copy.deepcopy(light);noShadow['shadows_enabled']=False;self.put(noShadow);clean=self.shot('box-light-no-shadow')
  self.put(light);hard=self.shot('box-hard-shadow');self.check('shared point-light shadow changes actual output',difference(clean,hard)>.1,difference(clean,hard))
  soft=copy.deepcopy(light);soft['light_softness']=100;self.put(soft);blur=self.shot('box-soft-shadow');self.check('softness changes actual output',difference(hard,blur)>.05,difference(hard,blur))
  floor=copy.deepcopy(soft);floor['layers']=[copy.deepcopy(self.base['layers'][1])];floor['layers'][0].update(parent_instance_id='',surface_role=2,rx=-90,y=350,z=350,sx=1.2,sy=1.1);floor['light_y']=-50;floor['light_z']=0
  floorOff=copy.deepcopy(floor);floorOff['shadows_enabled']=False;self.put(floorOff);a=self.shot('floor-alone-no-shadow');self.put(floor);b=self.shot('floor-alone-shadows');self.check('floor never shadows itself',difference(a,b)<.02,difference(a,b))
  cross=copy.deepcopy(self.base);cross.update(camera_x=0,camera_y=0,camera_z=-1500,camera_rx=0);cross['layers']=copy.deepcopy(self.layers[3:]);cross['layers'][0].update(ry=45);cross['layers'][1].update(ry=-45);self.put(cross);im=self.shot('crossed-cards')
  left,right=im.getpixel((430,270)),im.getpixel((530,270));self.check('intersecting cards change front surface across crossing',left[2]>left[0] and right[0]>right[2],dict(left=left,right=right))
  self.put(self.base);self.n.command('ui-refresh');self.n.command('ui-save');self.check('render reports no pipeline failures',self.n.get().get('_metrics',{}).get('failures')==0,self.n.get().get('_metrics'))
  dump(self.out/'saved-state.json',self.n.get());self.o.close()
if __name__=='__main__':
 ap=argparse.ArgumentParser();ap.add_argument('bridge',type=Path);ap.add_argument('out',type=Path);a=ap.parse_args();p=Probe(a.bridge,a.out);p.run();raise SystemExit(any(c['status']=='FAIL' for c in p.checks))
