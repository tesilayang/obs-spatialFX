"""Verify the FX checkbox and echo tracks through the installed OBS Dock."""
import argparse
import copy
from pathlib import Path

from v370_persistence import track
from v370_probe import Probe
from v380_acceptance import fx, ramp, stack


def run(bridge, out):
    p = Probe(bridge, out)
    n = p.n
    try:
        model = copy.deepcopy(p.base)
        model["schema_version"] = 8
        echo = fx("FX01.7", {"mode": 0}, gradient=ramp(),
                  animation=[track("stop.0.r", [(0, .3), (2, .8)]),
                             track("strength", [(0, .4), (2, .9)])])
        sibling = copy.deepcopy(echo)
        sibling["instance_id"] = "second-echo"
        model["layers"][0]["fx_stack"] = stack(echo, sibling)
        p.put(model)
        n.command("ui-refresh")
        n.command("ui-tab", value=2)
        prefix = "spatial.fx34.wall."
        button = prefix + "FX01.7.animation"
        enabled = prefix + "FX01.7.enabled"
        group = prefix + "group7"
        picker = "spatial.editor-object"
        n.click(button)
        controls = n.inspect("echo-timeline-inspector.png")
        handle = controls[picker]["data"]
        tracks = {item["data"] for item in controls["spatial.curve-parameter32"]["items"]}
        p.check("echo inspector and curve picker expose numeric controls and omit setup",
                {"strength", "spacing", "fade", "soften"} <= tracks and
                not any(k in {"mode", "blend_mode"} or k.startswith(("stop.", "color.")) for k in tracks) and
                "spatial.param32.spacing" in controls and "spatial.param32.stop.0.r" not in controls)
        n.command("ui-tab", value=2)
        n.click(prefix + "second-echo.animation")
        sibling_handle = n.inspect()[picker]["data"]
        p.check("two instances of one processor select distinct timeline rows", sibling_handle != handle)
        n.command("ui-tab", value=2)
        n.click(button)
        n.command("ui-tab", value=2)
        before = n.get()["layers"][0]["fx_stack"]["effects"]
        n.flag(enabled, False)
        controls = n.inspect("unchecked-echo.png")
        items = {i["data"]: i["text"] for i in controls[picker]["items"]}
        after = n.get()["layers"][0]["fx_stack"]["effects"]
        p.check("uncheck immediately removes only the chosen row and disables its shortcut",
                handle not in items and sibling_handle in items and controls[picker]["data"] != handle
                and not controls[button]["enabled"])
        p.check("uncheck retains metadata, animation and the second instance",
                after == [dict(before[0], enabled=False), before[1]])
        n.flag(enabled, True)
        n.flag(group, False)
        items = {i["data"]: i["text"] for i in n.inspect()[picker]["items"]}
        p.check("disabling only the group leaves its checked rows marked disabled",
                "已停用" in items.get(handle, "") and "已停用" in items.get(sibling_handle, ""))
        n.flag(group, True)
        n.click(button)
        controls = n.inspect("restored-echo-timeline.png")
        p.check("recheck restores the exact original instance and animation",
                controls[picker]["data"] == handle and
                n.get()["layers"][0]["fx_stack"]["effects"] == before)
    finally:
        p.o.close()
    return any(row["status"] == "FAIL" for row in p.checks)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("bridge", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    raise SystemExit(run(args.bridge, args.out))
