"""Verify particle sprites and the standalone flame on the installed OBS renderer."""
import argparse
import copy
from itertools import combinations
from pathlib import Path

from PIL import ImageChops, ImageStat
from v380_acceptance import Acceptance


def alpha_difference(a, b):
    return ImageStat.Stat(ImageChops.difference(a.getchannel("A"), b.getchannel("A"))).mean[0]


def run(bridge, out):
    p = Acceptance(bridge, out)
    m = copy.deepcopy(p.base)
    m.update(camera_x=0, camera_y=0, camera_z=-1500, camera_rx=0, camera_fov=45,
             layers=[], generators=[])
    frames = {}
    try:
        p.put(m)
        clear = p.shot("off")
        for kind in ("fire", "cross_sparkle", "bokeh", "neon_heart"):
            item = dict(type=kind, id=kind, label=kind, enabled=True, side=0)
            m["generators"] = [item]
            p.put(m, sec=1.0)
            first = p.shot(kind)
            frames[kind] = first
            bins = first.getchannel("A").histogram()
            p.check(kind + " has visible coverage and soft edges at default settings",
                    sum(bins[20:]) > 120 and sum(bins[5:100]) > 80,
                    {"alpha20plus": sum(bins[20:]), "translucent": sum(bins[5:100])})
            p.put(m, sec=2.0)
            delta = alpha_difference(first, p.shot(kind + "-moving"))
            p.check(kind + " changes silhouette or coverage over time", delta > .012, delta)
            item["opacity"] = 0
            p.put(m)
            p.check(kind + " contributes zero pixels at opacity zero",
                    alpha_difference(clear, p.shot(kind + "-zero")) == 0)
        for a, b in combinations(frames, 2):
            delta = alpha_difference(frames[a], frames[b])
            p.check(a + " and " + b + " have distinct alpha masks", delta > .04, delta)
        metrics = p.n.get()["_metrics"]
        p.check("no particle GPU errors", metrics["failures"] == 0, metrics)
    finally:
        p.o.close()
    return any(c["status"] == "FAIL" for c in p.checks)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("bridge", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    raise SystemExit(run(args.bridge, args.out))
