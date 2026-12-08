"""Verify the display order, persisted controls and projected size range."""
import argparse
import copy
from pathlib import Path

from v380_acceptance import Acceptance, stack


def run(bridge,out):
    p=Acceptance(bridge,out)
    m=copy.deepcopy(p.base)
    m.update(camera_rx=0,camera_y=0,camera_z=-1400,camera_fov=44,layers=[])
    try:
        for kind in ('bokeh','neon_heart','cross_sparkle'):
            spans=[]
            for seed in range(1,13):
                m['generators']=[dict(id='light',type=kind,enabled=True,side=0,count=1,
                      size=135,seed=seed,depthScale=1,breathAmount=0,twinkle=0,speed=0,sway=0,wind=0)]
                p.put(m,sec=1)
                img=p.shot(f'{kind}-size-{seed}')
                box=img.getchannel('A').point(lambda a:255 if a>12 else 0).getbbox()
                if box:spans.append(max(box[2]-box[0],box[3]-box[1]))
            p.check(kind+' at full size spread has more than 6x measured diameter range',
                    len(spans)>=5 and max(spans)>6*min(spans),spans)
        actor=copy.deepcopy(p.layers[2])
        actor.update(x=0,y=0,z=0,parent_instance_id='',surface_role=0,animation_space='world',fx_stack=stack())
        m.update(layers=[actor],generators=[])
        p.put(m)
        n=p.n
        n.command('ui-refresh')
        n.command('ui-tab',value=2)
        n.flag('spatial.fx380.generator.fold',True)
        n.click('spatial.fx34.actor.group8')
        controls=n.inspect('particle-order.png')
        for scope in ('global','layer.actor'):
            prefix='spatial.generator380.'+scope+'.'
            rows=sorted((data['y'],name[len(prefix):-len('.create')]) for name,data in controls.items()
                        if name.startswith(prefix) and name.endswith('.create') and data['visible'])
            names=[i[1] for i in rows]
            i=names.index('dust') if 'dust' in names else -1
            p.check(scope+' displays the four neighboring FX in order',i>=0 and names[i:i+4]==
                    ['dust','cross_sparkle','bokeh','neon_heart'],names)
        n.click('spatial.generator380.global.cross_sparkle.create')
        g=n.get()['generators'][0]
        prefix='spatial.generator380.'+g['id']+'.'
        n.number(prefix+'breathAmount',.78)
        n.number(prefix+'breathPeriod',4.25)
        g=n.get()['generators'][0]
        p.check('native spin edits persist in stage settings',
                abs(g['breathAmount']-.78)<1e-6 and abs(g['breathPeriod']-4.25)<1e-6)
        n.command('ui-save')
    finally:
        p.o.close()
    return any(c['status']=='FAIL' for c in p.checks)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('bridge',type=Path)
    parser.add_argument('out',type=Path)
    args=parser.parse_args()
    raise SystemExit(run(args.bridge,args.out))
