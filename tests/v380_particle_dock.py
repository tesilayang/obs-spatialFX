"""Exercise particle ownership, live Qt window creation and compact FX layout inside OBS."""
import argparse
import copy
from pathlib import Path

from v370_probe import difference, dump
from v380_acceptance import Acceptance, fx, stack


def run(bridge, out):
    p = Acceptance(bridge, out)
    n = p.n
    try:
        m = copy.deepcopy(p.base)
        actor = copy.deepcopy(p.layers[2])
        actor.update(x=0, y=0, z=0, parent_instance_id='', surface_role=0, animation_space='world',
                     label='测试长名称 / Actor ' * 14, fx_stack=stack(fx('FX12.9')))
        m.update(camera_rx=0, camera_y=0, camera_z=-1500, layers=[actor], generators=[])
        p.put(m, sec=1)
        n.command('ui-refresh')
        n.command('ui-tab', value=2)
        n.command('ui-fx-shows', start=True)
        n.click('spatial.fx380.generator.fold')
        n.click('spatial.generator380.global.bokeh.create')
        p.check('global emitter committed before editing layer',
                any(g['type']=='bokeh' for g in n.get()['generators']))
        group='spatial.fx34.actor.group8'
        before=n.inspect()[group]
        p.check('layer particle group starts collapsed and available',before['visible'] and not before['checked'])
        n.click('spatial.fx34.actor.group8')
        controls=n.inspect()
        dump(out/'scope-controls.json',{k:v for k,v in controls.items() if 'generator380' in k or k.endswith(('group8','section8','layerPanel','fx-panel34'))})
        n.click('spatial.generator380.layer.actor.neon_heart.create')
        state = n.get()
        global_id = next(g['id'] for g in state['generators'] if g['type']=='bokeh')
        mine = next(g for g in state['generators'] if g['type']=='neon_heart')
        p.check('native controls create separate global and actor-owned generators',
                mine.get('owner_instance_id')=='actor' and
                not next(g for g in state['generators'] if g['id']==global_id).get('owner_instance_id'))
        shows = n.command('ui-fx-shows')['ui']['shows']
        p.check('opening and adding both scopes shows no temporary windows', not shows, shows)
        control = 'spatial.generator380.'+mine['id']+'.x'
        n.number(control, -2000)
        n.number(control, 2000)
        n.number(control, 0)
        for width in (520, 360, 290):
            n.command('ui-fx-width',width=width)
            n.command('ui-scroll',widget='spatial.fx-scroll34',target=control)
            result = n.command('ui-fx-width',capture=f'fx-{width}.png')['ui']
            result.pop('authoritative',None)
            dump(out/f'layout-{width}.json',result)
            fields=result['fields']
            clipped=[f for f in fields if f['innerH']<f['fontH'] or f['innerW']<f['textW']+2]
            p.check(f'{width}px FX page fits viewport with full number text',
                    len(fields)>20 and result['horizontalMaximum']==0 and not clipped,
                    dict(viewport=result['viewportWidth'],content=result['contentWidth'],fields=len(fields),clipped=clipped))
        # Compare stage output with deterministic timeline time and identical base layer.
        n.command('ui-scroll',widget='spatial.fx-scroll34',value=0)
        n.flag('spatial.fx34.actor.group8',False)
        group_off=p.shot('group-off')
        suspended=n.get()
        p.check('group off retains actor generator identity and independent global emitter',
                {g['id'] for g in suspended['generators']}=={global_id,mine['id']})
        n.flag('spatial.fx34.actor.group8',True)
        group_on=p.shot('group-on')
        p.check('group reactivation changes the rendered stage',difference(group_off,group_on)>.05)
        n.command('ui-save')
        saved = n.get()
        p.put(saved)
        restored=n.get()
        p.check('settings roundtrip preserves both identities and their scopes',
                {(g['id'],g.get('owner_instance_id','')) for g in restored['generators']}==
                {(global_id,''),(mine['id'],'actor')})
        dump(out/'saved-generators.json', restored['generators'])
    finally:
        p.o.close()
    return any(c['status']=='FAIL' for c in p.checks)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('bridge',type=Path)
    parser.add_argument('out',type=Path)
    args=parser.parse_args()
    raise SystemExit(run(args.bridge,args.out))

