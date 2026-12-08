"""Direct installed OBS checks for bend travel and narrow light-page layouts."""
import argparse
import copy
from pathlib import Path
from v380_acceptance import Acceptance, fx
from v370_probe import difference

def run(bridge, out):
    p = Acceptance(bridge,out)
    m = copy.deepcopy(p.base)
    m.update(camera_x=0,camera_y=0,camera_z=-1500,camera_rx=0,camera_fov=50,light_type=2,light_present=True)
    m['layers']=[copy.deepcopy(p.layers[2])]
    l=m['layers'][0]
    l.update(parent_instance_id='',surface_role=0,animation_space='world',x=0,y=0,z=0)
    # A long imported name must not determine the width of the dock.
    l['label']='Foreground layer / 带有很长名称的已导入素材 · '*8
    for axis in (0,1):
        frames={}
        for value in (0,1.4,4,7,-7):
            l['fx_stack']=dict(attached=True,catalog_revision=380,group_states=[{'enabled':i==5} for i in range(1,11)],effects=[fx('FX10.1',dict(axis=axis,bend=value,shade=.35,perspective=.2))])
            p.put(m)
            frames[value]=p.shot('bend-'+str(axis)+'-'+str(value))
        p.check('axis %d bend keeps increasing past previous limit'%axis,
            difference(frames[7],frames[4])>.06 and difference(frames[4],frames[1.4])>.06,
            [difference(frames[7],frames[4]),difference(frames[4],frames[1.4])])
        p.check('axis %d signed extremes retain source and opposite shading'%axis,
            frames[7].getchannel('A').getbbox() and difference(frames[7],frames[-7])>.008)
    n=p.n
    n.command('ui-refresh')
    n.command('ui-tab',value=1)
    n.flag('spatial.spot380.fold',True)
    n.flag('spatial.spot380.beamfold',True)
    for width in (560,360,290):
        n.command('ui-light-width',width=width)
        layout=n.command('ui-light-width')['ui']
        layout={key:layout[key] for key in ('viewportWidth','contentWidth','horizontalMaximum')}
        controls=n.inspect('lights-'+str(width)+'.png')
        buttons=[controls['spatial.add-'+k] for k in ('point-light','area-light','spot-light380')]
        p.check('light page fits %dpx with both spotlight sections expanded'%width,
            layout['horizontalMaximum']==0 and layout['viewportWidth']>=layout['contentWidth']
            and len({b['y'] for b in buttons})==1 and all(b['width']>=50 for b in buttons),layout)
    p.o.close()
    return any(c['status']=='FAIL' for c in p.checks)

if __name__=='__main__':
    args=argparse.ArgumentParser()
    args.add_argument('bridge',type=Path)
    args.add_argument('out',type=Path)
    opt=args.parse_args()
    raise SystemExit(run(opt.bridge,opt.out))

