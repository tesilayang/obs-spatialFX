"""Verify the live owner on every decoded OBS output frame while echoes overlap it."""
import argparse
import copy
import math
import shutil
import subprocess
import time
from pathlib import Path

from PIL import Image
from v380_acceptance import Acceptance, fx, stack, track


def record(p, label, seconds):
    p.o.call("StartRecord")
    try:
        time.sleep(seconds)
    finally:
        path = Path(p.o.call("StopRecord")["outputPath"])
    destination = p.out / (label + path.suffix)
    deadline = time.monotonic() + 20
    while True:
        try:
            path.replace(destination)
            break
        except PermissionError:
            if time.monotonic() >= deadline:
                raise
            time.sleep(.1)
    return destination


def scan_frames(ffmpeg, recording):
    # At every pose the opaque red subject covers the centre 12 pixels.
    # Green pixels outside this patch establish that history actually drew.
    pixels = subprocess.check_output([
        ffmpeg, "-v", "error", "-i", str(recording), "-vf",
        "scale=320:180,crop=320:2:0:90", "-vsync", "0",
        "-f", "rawvideo", "-pix_fmt", "rgb24", "-",
    ])
    stride = 320 * 2 * 3
    frames, unstable, with_history = len(pixels) // stride, [], 0
    for frame in range(frames):
        row = pixels[frame * stride:frame * stride + 320 * 3]
        samples = list(zip(row[::3], row[1::3], row[2::3]))
        if any(r < 170 or g > 55 or b > 55 for r, g, b in samples[154:166]):
            unstable.append(frame)
        if sum(g > 70 and g > r + 35 and g > b + 35 for r, g, b in samples) >= 2:
            with_history += 1
    return dict(frames=frames, unstable=unstable, frames_with_trail=with_history)


def long_trail(p, model, layer, green, video):
    fps = video["fpsNumerator"] / video["fpsDenominator"]
    interval = 600 / fps
    layer.update(depth_order=0, rx=0, animation=[
        track("x", [(0, -600), (.1, -600), (.3, 600), (interval * 2, 600)])])
    model["loop"] = False
    layer["fx_stack"] = stack(fx("FX01.7", dict(mode=0, count=1, spacing=600, ratio=100,
                                tint=1, fade=1, decay=.98), gradient=green))
    start = time.monotonic()
    p.put(model, playing=True)
    left = round(480 - 600 * 270 / (1500 * math.tan(math.radians(25))))
    for when, label in ((.9, "long-trail-held"), (1.15, "long-trail-expired")):
        time.sleep(max(0, start + when * interval - time.monotonic()))
        image = p.shot(label)
        history = image.getpixel((left, 270))
        owner = image.getpixel((960 - left, 270))
        expected = history[1] > 170 and history[0] < 55 if when < 1 else history[3] < 20
        p.check(label, expected and owner[0] > 170 and owner[1] < 55,
                dict(fps=fps, elapsed=time.monotonic()-start, original=owner, old_position=history,
                     adjacent_poses_world_distance=1200))


def run(args):
    p = Acceptance(args.bridge, args.out.resolve())
    directory = p.o.call("GetRecordDirectory")["recordDirectory"]
    try:
        p.o.call("SetRecordDirectory", dict(recordDirectory=str(p.out)))
        video = p.o.call("GetVideoSettings")
        item = p.o.call("GetSceneItemId", dict(sceneName=p.scene, sourceName=p.stage))
        p.o.call("SetSceneItemTransform", dict(sceneName=p.scene, sceneItemId=item["sceneItemId"],
                 sceneItemTransform=dict(boundsType="OBS_BOUNDS_STRETCH", boundsWidth=video["baseWidth"],
                                         boundsHeight=video["baseHeight"], positionX=0, positionY=0, alignment=5)))
        source = next(s["inputName"] for s in p.o.call("GetInputList")["inputs"]
                      if s["inputUuid"] == p.layers[2]["uuid"])
        red = p.out / "opaque-red.png"
        Image.new("RGBA", (300, 600), (255, 0, 0, 255)).save(red)
        p.o.call("SetInputSettings", dict(inputName=source, inputSettings={"file": str(red)}, overlay=True))
        model = copy.deepcopy(p.base)
        model.update(camera_x=0, camera_y=0, camera_z=-1500, camera_rx=0, camera_fov=50, loop=True)
        layer = copy.deepcopy(p.layers[2])
        model["layers"] = [layer]
        layer.update(parent_instance_id="", surface_role=0, animation_space="world", z=0,
                     animation=[track("x", [(0, -70), (.7, 70), (1.4, -70)])])
        green = dict(stops=[dict(id=str(n), position=n, r=0, g=1, b=0, alpha=1) for n in (0, 1)])
        layer["fx_stack"] = stack(fx("FX01.7", dict(mode=0, count=8, spacing=2, ratio=100,
                                tint=1, fade=1, decay=.98), gradient=green))
        for order, angle, label in ((0, 25, "tilted-owner"), (-10, 0, "negative-order-owner"),
                                    (0, 0, "small-z-crossing")):
            layer.update(depth_order=order, rx=angle)
            if label == "small-z-crossing":
                layer["animation"].append(track("z", [(0, -.01), (.7, .01), (1.4, -.01)]))
            p.put(model, playing=True)
            time.sleep(.5)
            data = scan_frames(args.ffmpeg, record(p, label, 2.2))
            p.check(label + " remains red in every recorded frame",
                    data["frames"] >= 40 and not data["unstable"], data)
            p.check(label + " has visible green historical pixels", data["frames_with_trail"] >= 8, data)
        long_trail(p, model, layer, green, video)
        p.check("echo render reports no pipeline failures", p.n.get()["_metrics"]["failures"] == 0)
    finally:
        try:
            if Path(directory).is_dir():
                p.o.call("SetRecordDirectory", dict(recordDirectory=directory))
        finally:
            p.o.close()
    return any(c["status"] == "FAIL" for c in p.checks)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("bridge", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--ffmpeg", default=shutil.which("ffmpeg") or "ffmpeg")
    raise SystemExit(run(parser.parse_args()))
