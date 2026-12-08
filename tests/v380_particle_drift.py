"""Probe drifting particle silhouettes and projected motion on the installed OBS stage."""
import argparse
import copy
from pathlib import Path

import numpy as np
from v380_acceptance import Acceptance


styles = ('dust', 'cross_sparkle', 'bokeh', 'neon_heart')


def run(bridge, out, baseline):
    p = Acceptance(bridge, out)
    m = copy.deepcopy(p.base)
    m.update(camera_rx=0,camera_y=0,camera_z=-1400,camera_fov=44,layers=[])

    def frame(kind, label, t=1, **values):
        m['generators']=[dict(id='probe',label=kind,type=kind,enabled=True,side=0,**values)]
        p.put(m,sec=t)
        return np.asarray(p.shot(label))

    try:
        for kind in styles:
            wall=copy.deepcopy(p.layers[0])
            wall.update(x=0,y=0,z=160,sx=3,sy=3,surface_role=0,parent_instance_id='',animation_space='world')
            actor=copy.deepcopy(p.layers[2])
            actor.update(x=0,y=0,z=60,surface_role=0,parent_instance_id='',animation_space='world')
            m['layers']=[wall,actor]
            frame(kind,kind+'-stage',size=100 if kind!='dust' else 10)
            m['layers']=[]
        for kind in ('bokeh','neon_heart','cross_sparkle'):
            still=dict(count=1,size=280,depthScale=0,spin=0,speed=0,wind=0,sway=0,twinkle=0,opacity=1)
            ref=frame(kind,kind+'-single',breathAmount=0,**still)
            if baseline:
                continue
            a=frame(kind,kind+'-still',t=2,breathAmount=0,**still)
            p.check(kind+' at zero movement, twinkle and breathing is stationary',np.array_equal(ref,a))
            if kind=='bokeh':
                alpha=a[:,:,3]
                p.check('bokeh single remains translucent even at full generator opacity',
                        20<int(alpha.max())<160,int(alpha.max()))
            else:
                active=dict(breathAmount=1,breathPeriod=2,**still)
                masks=[frame(kind,kind+'-breath-'+str(i),t=i*.5,**active)[:,:,3]>28 for i in range(4)]
                areas=[int(x.sum()) for x in masks]
                p.check(kind+' changes projected area with only size breathing active',
                        min(areas)>0 and max(areas)>min(areas)*1.8,areas)
                if kind=='neon_heart':
                    p.check('neon heart has a bright neutral core',bool(((a[:,:,:3].min(axis=2)>220)&(a[:,:,3]>180)).any()))
        # Isolate identical emitter geometry across seeds. Other animation is disabled.
        directions=[]
        for seed in range(1,11):
            settings=dict(count=1,size=70,depthScale=0,seed=seed,spin=0,sway=0,wind=0,
                          speed=90,twinkle=0,breathAmount=0,width=1400,height=800)
            samples=[]
            for idx,t in enumerate((.5,.9)):
                a=frame('bokeh',f'heading-{seed}-{idx}',t=t,**settings)[:,:,3]
                y,x=np.where(a>12)
                if len(x):samples.append(np.array([x.mean(),y.mean()]))
            if len(samples)==2:
                dx,dy=samples[1]-samples[0]
                if abs(dx)<60 and abs(dy)<60:directions.append([round(dx,2),round(dy,2)])
        p.check('seeded velocities span positive and negative X and Y',
                all(min(v[j] for v in directions)<-1 and max(v[j] for v in directions)>1 for j in (0,1))
                if directions else False,directions)
        if not baseline:
            p.check('no GPU pipeline errors',p.n.get()['_metrics']['failures']==0)
    finally:
        p.o.close()
    return any(c['status']=='FAIL' for c in p.checks)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('bridge',type=Path)
    parser.add_argument('out',type=Path)
    parser.add_argument('--baseline',action='store_true')
    args=parser.parse_args()
    raise SystemExit(run(args.bridge,args.out,args.baseline))
