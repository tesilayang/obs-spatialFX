"""Measure local light, contour and source coverage on real OBS screenshots."""
import argparse
import copy
import math
import time
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw
from v370_probe import Probe


def run(bridge, out):
    p = Probe(bridge, out)
    m = copy.deepcopy(p.base)
    m.update(schema_version=8, camera_x=0, camera_y=0, camera_z=-1500,
             camera_rx=0, camera_fov=40, fx_enabled=False, light_enabled=False)
    layer = copy.deepcopy(p.layers[3])
    scale = 1500 * math.tan(math.radians(20)) / 270
    layer.update(x=0, y=0, z=0, sx=scale, sy=scale, surface_role=0,
                 import_width=320, import_height=180)
    m['layers'] = [layer]
    fixture = Image.new('RGBA', (320, 180), (27, 38, 51, 255))
    d = ImageDraw.Draw(fixture)
    d.ellipse((286, 84, 298, 96), fill='white')
    d.rectangle((95, 48, 150, 128), fill=(90, 110, 75, 255))
    path = (out / 'optics-input.png').resolve()
    fixture.save(path)
    p.o.call('SetInputSettings', dict(inputUuid=layer['uuid'], inputSettings={'file': str(path)}))
    time.sleep(.35)

    def frame(name, effect=None, params=None, enabled=True):
        effects = [] if not effect else [dict(id=effect, instance_id=effect, enabled=enabled,
            strength=1, parameters=params or {}, color={'r': 1, 'g': .3, 'b': .15})]
        layer['fx_stack'] = dict(attached=True, catalog_revision=380,
            group_states=[dict(enabled=True) for _ in range(10)], effects=effects)
        p.put(m)
        return p.shot(name)

    base = frame('00-original')
    box = base.getchannel('A').getbbox()
    if not box:
        raise RuntimeError('No unfiltered test subject in OBS screenshot')
    left, top, right, bottom = box
    width, height = right-left, bottom-top

    def xy(x, y):
        return round(left+x*width/320), round(top+y*height/180)

    def rgb(im, x, y):
        return im.getpixel(xy(x, y))[:3]

    def alpha(im, x, y=90):
        return im.getpixel(xy(x, y))[3]

    p.check('test subject preserves known opaque source and clear margins',
            alpha(base, 30) == 255 and alpha(base, 325) == 0 and min(rgb(base, 292, 90)) > 200,
            {'subject': box})
    for label, effect in [('rays', 'FX04.5'), ('ghosts', 'FX04.6')]:
        default = frame(label+'-defaults', effect)
        samples = range(323, 380) if label == 'rays' else range(-145, -3)
        # Default radial center is above the emitter. Follow the line across the right boundary.
        profile = [alpha(default, x, 90 + (x-292)*36/132 if label=='rays' else 90) for x in samples]
        p.check(label+' default has visible coverage beyond the source rectangle',
                max(profile) > 2, {'peakAlpha': max(profile)})
        neutral = frame(label+'-gain-zero', effect, dict(gain=0))
        p.check(label+' zero gain keeps original pixels and coverage',
                ImageChops.difference(neutral, base).convert('RGB').getextrema()==((0,0),)*3
                and neutral.getchannel('A').tobytes()==base.getchannel('A').tobytes())
    ghosts = frame('ghosts-four', 'FX04.6', dict(radius=8, gain=2, count=4))
    # Outside the opaque source the third and fourth reflected copies are separated by clear space.
    p.check('ghost layers stay separately visible along the reflected axis',
            alpha(ghosts, -130)>8 and alpha(ghosts, -70)>8 and alpha(ghosts, -100)<min(alpha(ghosts,-130), alpha(ghosts,-70))*.5,
            {'outer': alpha(ghosts,-130), 'gap': alpha(ghosts,-100), 'inner': alpha(ghosts,-70)})
    soft = frame('anime-diffusion', 'FX13.2', dict(radius=34, amount=1, mode=0, saturation=1, tint=0))
    # An isolated bright disk in an opaque dark field should produce a smooth local falloff.
    profile = [rgb(soft, x, 90)[0] for x in range(299, 320)]
    p.check('anime soft light falls off continuously next to the highlight',
            profile[2]>profile[-1]+4 and max(b-a for a,b in zip(profile,profile[1:]))<=2,
            {'redProfile': profile})
    glow = frame('inner-glow', 'FX06.1')
    p.check('inner glow preserves the source and lights its opaque rectangle edge',
            abs(rgb(glow,40,90)[2]-rgb(base,40,90)[2])<=1 and alpha(glow,40)==255 and
            rgb(glow,2,90)[0]>rgb(base,2,90)[0]+3 and alpha(glow,-4)==0)
    sketch = frame('edge-overlay', 'FX06.2', dict(radius=3, threshold=.05, softness=.05, mode=0))
    p.check('sketch overlay keeps the original center and colors a real interior detail',
            rgb(sketch,120,90)==rgb(base,120,90) and alpha(sketch,120)==255 and
            max(rgb(sketch,x,90)[0]-rgb(base,x,90)[0] for x in range(91,100))>10)
    paper = frame('edge-paper', 'FX06.2', dict(radius=3, threshold=.05, softness=.05, mode=1))
    p.check('paper mode changes the background and retains coverage',
            rgb(paper,120,90)!=rgb(sketch,120,90) and alpha(paper,120)==255 and alpha(paper,-5)==0)
    for effect in ('FX04.5','FX04.6','FX13.2','FX06.1','FX06.2'):
        disabled = frame('disabled-'+effect, effect, enabled=False)
        p.check(effect+' toggle restores original RGBA', disabled.tobytes()==base.tobytes())
    # A transparent sprite has two independent boundaries, the painted shape and the image rectangle.
    sprite = Image.new('RGBA',fixture.size)
    d = ImageDraw.Draw(sprite)
    d.ellipse((286,84,298,96),fill='white')
    d.rectangle((95,48,150,128),fill=(90,110,75,255))
    path = (out/'transparent-input.png').resolve()
    sprite.save(path)
    p.o.call('SetInputSettings', dict(inputUuid=layer['uuid'],inputSettings={'file':str(path)}))
    time.sleep(.35)
    clear = frame('transparent-original')
    result = frame('transparent-rays', 'FX04.5')
    points = [alpha(result,x,90+(x-292)*36/132) for x in (306,313,327,344)]
    p.check('ray crosses transparent silhouette and image border without a gap',
            alpha(clear,306)==0 and min(points)>2, points)
    for effect in ('FX06.1','FX06.2','FX13.2'):
        subject = frame('transparent-'+effect,effect)
        p.check(effect+' preserves the complete sprite alpha channel',
                clear.getchannel('A').tobytes()==subject.getchannel('A').tobytes())
    for effect in ('FX04.5','FX04.6'):
        excluded = frame('transparent-threshold-one-'+effect,effect,dict(threshold=1))
        p.check(effect+' threshold one excludes all SDR emitters',
                max(c[1] for c in ImageChops.difference(clear,excluded).getextrema())<=1)
    for label, effect, params in [
            ('bloom','FX04.0',dict(radius=60,threshold=.2,gain=4)),
            ('star','FX04.1',dict(length=90,threshold=.05,rays=1,gain=4,tolerance=1)),
            ('shadow','FX05.5',dict(mode=0,distance=60,radius=6,opacity=1,angle=0))]:
        existing = frame('related-'+label,effect,params)
        p.check(label+' still paints outside the shared padded surface source rectangle',
                max(alpha(existing,x) for x in range(321,375))>1)
    outline = frame('related-gradient-outline','FX06.0',dict(position=0,width=8,gradient_mode=1))
    p.check('outline keeps gradient sampling and can draw above the transparent boundary',
            alpha(outline,316)==0 and alpha(outline,153)>50 and rgb(outline,120,90)==rgb(clear,120,90))
    metrics = p.n.get()['_metrics']
    p.check('all selected GPU shaders render successfully', metrics['failures']==0, metrics)
    p.o.close()
    return any(row['status']=='FAIL' for row in p.checks)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('bridge', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    raise SystemExit(run(args.bridge, args.out))
