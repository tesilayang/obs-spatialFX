"""Installed OBS33 assembly UI acceptance; run only after performance sampling.

  python tests/v370_ui_acceptance.py BRIDGE_DIRECTORY OUTPUT_DIRECTORY

Uses the existing public native Qt QA bridge and a uniquely named Probe fixture.
Does not install, restart OBS, modify the bridge, or delete pre-existing scenes.
Screenshots emitted by ui-inspect live in BRIDGE_DIRECTORY; copies and a manifest
are retained in OUTPUT_DIRECTORY. The script never marks an unexecuted case PASS.

Not exercised here: native title-bar close (the bridge has no generic close),
pointer hit-testing/overlap cycling, and the custom-button animation reset modal.
Those paths have focused Qt unit coverage; they are explicitly NOT RUN below.
"""
import argparse
import copy
import math
import shutil
import time
import traceback
from pathlib import Path

from v370_probe import Probe, dump


ROLE = 'spatial.assembly-role370'
PARENT = 'spatial.assembly-parent370'
LAYER = 'spatial.assembly-layer370'
VIEW = 'spatial.structure-view370'
PREVIEW = 'spatial.assembly-preview370'
APPLY = 'spatial.assembly-apply370'
CANCEL = 'spatial.assembly-cancel370'
WIDTH = 'spatial.assembly-width370'
HEIGHT = 'spatial.assembly-height370'
DEPTH = 'spatial.assembly-depth370'


def stable(state):
    """Exclude clock/telemetry fields, while comparing all authored content."""
    state = copy.deepcopy(state)
    for key in ('_metrics', 'play_token', 'timeline_position',
                'timeline_position_us', 'playing', 'timeline_preview',
                'animation_duration'):
        state.pop(key, None)
    return state


def layer(state, instance_id):
    return next(item for item in state['layers']
                if item['instance_id'] == instance_id)


def near_vector(first, second, tolerance=1e-4):
    return len(first) == len(second) and all(
        math.isclose(a, b, abs_tol=tolerance, rel_tol=0)
        for a, b in zip(first, second))


class AssemblyUiProbe(Probe):
    def __init__(self, bridge, out):
        self.bridge = bridge.resolve()
        self.screenshots = []
        super().__init__(bridge, out)
        self.screenshot_prefix = 'v370-ui-' + str(time.time_ns())

    def fixture(self):
        state = copy.deepcopy(self.base)
        wall = copy.deepcopy(self.layers[0])
        wall.update(instance_id='wall', label='wall', surface_role=1,
                    parent_instance_id='', x=0, y=0, z=900, animation=[])
        floor_a = copy.deepcopy(self.layers[1])
        floor_a.update(instance_id='floor-a', label='floor-a', surface_role=2,
                       parent_instance_id='wall', maintain_connection=True,
                       assembly_depth=1100, x=0, y=0, z=0, rx=0, ry=0, rz=0,
                       animation=[], animation_space='world')
        floor_b = copy.deepcopy(self.layers[1])
        floor_b.update(instance_id='floor-b', label='floor-b', surface_role=2,
                       parent_instance_id='', x=850, y=500, z=100, rx=-90,
                       ry=0, rz=0, animation=[], animation_space='world')
        actor_a = copy.deepcopy(self.layers[2])
        actor_a.update(instance_id='actor-a', label='actor-a', surface_role=0,
                       parent_instance_id='', x=-200, y=0, z=200, animation=[],
                       animation_space='world')
        actor_b = copy.deepcopy(self.layers[2])
        actor_b.update(instance_id='actor-b', label='actor-b', surface_role=6,
                       parent_instance_id='floor-b', x=0, y=0, z=0,
                       anchor_u=.5, anchor_v=1, animation=[],
                       animation_space='floor_local')
        state.update(layers=[wall, floor_a, floor_b, actor_a, actor_b],
                     playing=False, fx_enabled=False, light_enabled=False,
                     presets_geometries=[], presets_motion_blocks=[],
                     presets_instances=[])
        return state

    def inspect(self, screenshot=None):
        args = {}
        if screenshot:
            filename = self.screenshot_prefix + '-' + screenshot + '.png'
            args.update(screenshot=filename, wholeWindow=True)
        response = self.n.command('ui-inspect', **args)['ui']
        controls = {item['name']: item for item in response['controls']}
        if screenshot:
            source, destination = self.bridge / filename, self.out / filename
            copied = source.is_file()
            if copied and source != destination:
                shutil.copy2(source, destination)
            self.screenshots.append(dict(case=screenshot, bridge=str(source),
                                         output=str(destination), copied=copied))
            dump(self.out / 'screenshots.json', self.screenshots)
            self.check(screenshot + ' native screenshot saved', copied,
                       str(source))
        return response, controls

    def authoritative(self):
        return self.inspect()[0]['authoritative']

    def select(self, index):
        self.n.combo(LAYER, index)
        _, controls = self.inspect()
        self.check('structure selection synchronizes editor row ' + str(index),
                   controls[LAYER]['data'] == index and
                   controls['spatial.editor-object']['data'] == index,
                   dict(structure=controls[LAYER],
                        editor=controls['spatial.editor-object']))

    def evaluate(self):
        response = self.n.command('v370-evaluate', time=0, motion=False)['ui']
        if 'surfaces' not in response:
            raise RuntimeError('Installed bridge has no v370-evaluate action')
        self.check('world surface evaluation is valid',
                   not response.get('error') and
                   all(item['valid'] for item in response['surfaces']), response)
        return {item['id']: item for item in response['surfaces']}

    def scroll_structure(self):
        self.n.command('ui-scroll', widget='spatial.editor-scroll33', target=ROLE)

    def run_ui(self):
        fixture = self.fixture()
        self.put(fixture)
        self.n.command('ui-refresh')
        self.n.command('ui-tab', value=0)
        _, controls = self.inspect()
        if not controls['spatial.structure-expand33']['checked']:
            self.n.click('spatial.structure-expand33')
        self.select(3)
        self.scroll_structure()
        baseline = self.authoritative()
        dump(self.out / 'before-assembly.json', baseline)
        self.n.command('ui-combo', widget=ROLE, value=6)
        _, controls = self.inspect()
        floor_ids = {item['data'] for item in controls[PARENT]['items']}
        self.check('insert chooses its own floor from independent instances',
                   floor_ids == {'', 'floor-a', 'floor-b'}, list(floor_ids))
        self.n.combo(PARENT, 'floor-a')
        self.check('role and floor draft leave authoritative model unchanged',
                   stable(self.authoritative()) == stable(baseline))
        self.n.click(APPLY)
        first_applied = self.authoritative()
        self.check('apply binds selected insert without changing the other group',
                   layer(first_applied, 'actor-a')['surface_role'] == 6 and
                   layer(first_applied, 'actor-a')['parent_instance_id'] == 'floor-a'
                   and layer(first_applied, 'actor-b')['parent_instance_id'] == 'floor-b'
                   and layer(first_applied, 'actor-a')['uuid'] ==
                   layer(first_applied, 'actor-b')['uuid'])
        surfaces = self.evaluate()
        self.check('each insert anchor contacts its own evaluated floor',
                   near_vector(surfaces['actor-a']['anchor'],
                               surfaces['actor-a']['contact']) and
                   near_vector(surfaces['actor-b']['anchor'],
                               surfaces['actor-b']['contact']))
        self.n.combo(PARENT, 'floor-b')
        self.n.click(PREVIEW)
        preview_state = self.n.get()
        preview_saved = self.authoritative()
        self.check('published preview changes renderer without persisting draft',
                   layer(preview_state, 'actor-a')['parent_instance_id'] == 'floor-b'
                   and stable(preview_saved) == stable(first_applied))
        self.inspect('preview-floor-b')
        self.n.click(CANCEL)
        self.check('cancel restores published and authoritative assembly',
                   stable(self.n.get()) == stable(first_applied) and
                   stable(self.authoritative()) == stable(first_applied))
        self.n.combo(PARENT, 'floor-b')
        self.n.click(APPLY)
        second_applied = self.authoritative()
        self.check('apply persists the selected insert floor change',
                   layer(second_applied, 'actor-a')['parent_instance_id'] == 'floor-b')
        self.n.click('spatial.undo32')
        self.check('one undo restores the complete prior assembly transaction',
                   stable(self.authoritative()) == stable(first_applied))
        self.n.click('spatial.redo32')
        self.check('redo restores the changed assembly transaction',
                   stable(self.authoritative()) == stable(second_applied))
        self.select(1)
        _, controls = self.inspect()
        self.check('connected floor derives both dimensions and exposes depth',
                   not controls[WIDTH]['enabled'] and
                   not controls[HEIGHT]['enabled'] and controls[DEPTH]['enabled']
                   and '参考面和进深' in controls[WIDTH]['tooltip'],
                   {name: controls[name] for name in (WIDTH, HEIGHT, DEPTH)})
        self.n.number(DEPTH, 1375)
        self.n.click(PREVIEW)
        dimensions = self.evaluate()['floor-a']
        self.check('depth edits drive actual evaluated panel dimension',
                   math.isclose(dimensions['width'], 1200, abs_tol=1e-4) and
                   math.isclose(dimensions['height'], 1375, abs_tol=1e-4),
                   dimensions)
        self.n.click(CANCEL)
        camera_before = {key: value for key, value in self.authoritative().items()
                         if key.startswith('camera_')}
        for index, name in enumerate(('front', 'side', 'top', 'isometric')):
            self.n.command('ui-combo', widget=VIEW, value=index)
            _, controls = self.inspect('structure-' + name)
            self.check(name + ' observation view is selected and visible',
                       controls[VIEW]['index'] == index and
                       controls['spatial.structure']['visible'])
        camera_after = {key: value for key, value in self.authoritative().items()
                        if key.startswith('camera_')}
        self.check('observation views preserve authored live camera',
                   camera_before == camera_after)
        self.n.click('spatial.structure-detach33')
        response, controls = self.inspect('floating-structure')
        self.check('floating window contains the same assembly controls',
                   controls[ROLE]['visible'] and controls[VIEW]['visible'] and
                   any(surface['name'] == 'spatial.structure-float33'
                       for surface in response['surfaces']))
        # Bridge cannot emit a generic QWidget close event. Return uses the same
        # reattach path; title-bar close is deliberately recorded NOT RUN below.
        self.n.click('spatial.structure-return33')
        response, controls = self.inspect('returned-structure')
        self.check('return restores structure and assembly controls to the dock',
                   controls['spatial.structure-body33']['visible'] and
                   controls[ROLE]['visible'] and
                   not any(surface['name'] == 'spatial.structure-float33'
                           for surface in response['surfaces']))
        self.select(3)
        _, controls = self.inspect()
        position = self.evaluate()['actor-a']['position']
        world_text = controls['spatial.assembly-world370']['text']
        self.check('linked insert displays evaluated read-only world position',
                   '只读' in world_text and '底板局部' in world_text and
                   all(format(value, '.2f') in world_text for value in position),
                   dict(text=world_text, evaluated=position))
        self.n.command('ui-save')
        dump(self.out / 'after-assembly.json', self.authoritative())
        for title in ('native floating title-bar close',
                      'pointer overlap selection cycling',
                      'custom animation-space reset modal buttons'):
            self.checks.append(dict(name=title, status='NOT RUN',
                                    details='Not exposed by this public QA script; '
                                            'covered by focused Qt unit tests.'))
        dump(self.out / 'checks.json', self.checks)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bridge', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    probe = None
    try:
        probe = AssemblyUiProbe(args.bridge, args.out)
        probe.run_ui()
        return int(any(item['status'] == 'FAIL' for item in probe.checks))
    except Exception:
        args.out.mkdir(parents=True, exist_ok=True)
        detail = traceback.format_exc()
        (args.out / 'error.txt').write_text(detail, encoding='utf-8')
        if probe:
            probe.check('UI acceptance execution completed', False, detail)
        print(detail, flush=True)
        return 1
    finally:
        if probe:
            # Restore an active assembly preview if an earlier assertion/bridge
            # operation raised. Do not close OBS or change unrelated scenes.
            try:
                _, controls = probe.inspect()
                if controls.get(CANCEL, {}).get('enabled'):
                    probe.n.click(CANCEL)
            except Exception:
                pass
            probe.o.close()


if __name__ == '__main__':
    raise SystemExit(main())
