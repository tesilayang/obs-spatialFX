"""Scoped real-OBS v3.7 preset/assembly persistence acceptance.

Run after restarting the isolated OBS33 QA bridge with v370-evaluate support:
  python tests/v370_persistence.py BRIDGE_DIRECTORY OUTPUT_DIRECTORY
Only uniquely named Probe fixtures and their restored copies are edited.
"""
import argparse
import copy
import json
import time
import traceback
from pathlib import Path

from obs_client import OBS
from v361_native import UI
from v370_probe import Probe, dump


def close(a, b, tolerance=1e-5):
    return abs(a - b) <= tolerance


def track(parameter, values):
    return dict(parameter=parameter, enabled=True, keys=[
        dict(time_us=str(round(seconds * 1e6)), value=value, mode=0)
        for seconds, value in values])


def recipe(state):
    value = state['presets_instances'][-1]['definition_snapshot']
    return json.loads(value) if isinstance(value, str) else value


def stage_entry(document):
    return next(source for source in document['sources']
                if source['id'] == 'obs_spatial_fx_stage')


def stable_state(state):
    state = copy.deepcopy(state)
    for key in ('_metrics', 'play_token', 'timeline_position', 'timeline_position_us',
                'playing', 'timeline_preview', 'animation_duration'):
        state.pop(key, None)
    return state


class PersistenceProbe(Probe):
    def evaluate(self, seconds, native=None):
        response = (native or self.n).command('v370-evaluate', time=seconds,
                                               motion=True)['ui']
        if 'surfaces' not in response:
            raise RuntimeError('v370-evaluate is unavailable; restart OBS with the new QA bridge')
        return response, {surface['id']: surface for surface in response['surfaces']}

    def fixture(self):
        state = copy.deepcopy(self.base)
        state.update(camera_x=0, camera_y=-250, camera_z=-1700, camera_rx=-10,
                     fx_enabled=False, light_enabled=False, playing=False,
                     timeline_position_us='0', presets_geometries=[],
                     presets_motion_blocks=[], presets_instances=[])
        first = copy.deepcopy(self.layers[1])
        first.update(instance_id='floor-a', label='floor-a', surface_role=2,
                     parent_instance_id='', animation_space='world',
                     x=100, y=300, z=0, rx=-90, sx=1, sy=1,
                     animation=[track('x', [(0, 100), (6, 250), (12, 400)])])
        second = copy.deepcopy(first)
        second.update(instance_id='floor-b', label='floor-b', x=-400, y=500,
                      z=200, animation=[])
        actor = copy.deepcopy(self.layers[2])
        actor.update(instance_id='actor-a', label='actor-a', surface_role=6,
                     parent_instance_id='floor-a', animation_space='floor_local',
                     x=10, y=0, z=-20, anchor_u=.5, anchor_v=1, animation=[])
        other = copy.deepcopy(actor)
        other.update(instance_id='actor-b', label='actor-b',
                     parent_instance_id='floor-b')
        state['layers'] = [first, second, actor, other]
        return state

    def check_pose(self, native, ids, seconds, suffix):
        response, surfaces = self.evaluate(seconds, native)
        self.check(suffix + ' valid evaluated surfaces at ' + str(seconds),
                   not response.get('error') and all(surfaces[ids[name]]['valid']
                                                   for name in ids), response)
        a, b = surfaces[ids['actor-a']], surfaces[ids['actor-b']]
        fa, fb = surfaces[ids['floor-a']], surfaces[ids['floor-b']]
        self.check(suffix + ' each insert contacts its own floor at ' + str(seconds),
                   close(a['anchor'][1], 300) and close(b['anchor'][1], 500)
                   and all(close(x, y) for x, y in zip(a['anchor'], a['contact']))
                   and all(close(x, y) for x, y in zip(b['anchor'], b['contact'])),
                   dict(actorA=a['anchor'], actorB=b['anchor']))
        self.check(suffix + ' moving floor contributes once at ' + str(seconds),
                   close(fa['position'][0], 100 + seconds * 25)
                   and close(fb['position'][0], -400)
                   and close(a['anchor'][0] - fa['position'][0],
                             b['anchor'][0] - fb['position'][0]),
                   dict(floorA=fa['position'], floorB=fb['position'],
                        actorA=a['anchor'], actorB=b['anchor']))
        if seconds == 1.5:
            self.check(suffix + ' native local motion reaches its authored quarter cycle',
                       close(abs(a['anchor'][0] - fa['position'][0] - 10), 45)
                       and close(abs(b['anchor'][0] - fb['position'][0] - 10), 45)
                       and close(a['anchor'][2], -20)
                       and close(b['anchor'][2], 180))
        if seconds in (0, 6, 12):
            self.check(suffix + ' local loop starts at authored slot at ' + str(seconds),
                       close(a['anchor'][0], 110 + seconds * 25)
                       and close(b['anchor'][0], -390)
                       and close(a['anchor'][2], -20)
                       and close(b['anchor'][2], 180))
        return response

    def run_persistence(self):
        state = self.fixture()
        self.put(state)
        self.n.command('ui-refresh')
        accepted = self.n.get()['layers']
        self.check('same OBS source has independent insert instance references',
                   accepted[2]['uuid'] == accepted[3]['uuid']
                   and accepted[2]['parent_instance_id'] == 'floor-a'
                   and accepted[3]['parent_instance_id'] == 'floor-b')
        response, _ = self.evaluate(0)
        dump(self.out / 'evaluate-initial.json', response)
        self.n.command('ui-tab', value=3)
        self.n.command('ui-list', widget='spatial.preset-targets361',
                       column=1, ids=['actor-a', 'actor-b'])
        self.n.command('ui-list', widget='spatial.preset-targets361', column=2, ids=[])
        self.n.combo('spatial.preset-motion-part361', 'M04')
        self.n.combo('spatial.preset-mask-part361', 'none')
        self.n.combo('spatial.preset-decor-part361', 'none')
        self.n.number('spatial.preset-start36', 0)
        self.n.number('spatial.preset-period36', 6)
        self.n.number('spatial.preset-cycles36', 2)
        self.n.number('spatial.preset-strength36', .6)
        self.n.flag('spatial.preset-loop36', True)
        self.n.flag('spatial.preset-camera36', False)
        self.n.click('spatial.preset-generate361')
        time.sleep(.2)
        preview = self.n.get()
        dump(self.out / 'generated-preview.json', preview)
        self.check('native generate creates one editable preset',
                   len(preview.get('presets_instances', [])) == 1
                   and not preview.get('presets_motion_blocks'))
        self.n.click('spatial.preset-apply36')
        committed = self.n.get()
        committed['playing'] = False
        self.n.request(committed)
        self.n.command('ui-refresh')
        applied = self.n.get()
        self.n.command('ui-save')
        saved = self.n.command('ui-inspect')['ui']['authoritative']
        dump(self.out / 'native-applied.json', applied)
        dump(self.out / 'saved-settings.json', saved)
        self.check('native apply persists schema7 snapshot and ordinary keys',
                   saved.get('schema_version') == 7 and not saved.get('document_error')
                   and len(saved.get('presets_instances', [])) == 1
                   and not saved.get('presets_motion_blocks')
                   and all(layer.get('animation') for layer in saved['layers'][2:]))
        spaces = {item['target']['instance_id']: item for item in recipe(saved)['motion_spaces']}
        self.check('saved resolved recipe names each insert coordinate owner',
                   recipe(saved).get('coordinate_schema') == 7
                   and all(spaces[actor]['space'] == 'floor_local'
                           and spaces[actor]['parent']['instance_id'] == floor
                           for actor, floor in [('actor-a', 'floor-a'), ('actor-b', 'floor-b')]))
        self.check('preset local motion preserves moving floor native track',
                   saved['layers'][0]['animation'][0]['keys'][1]['value'] == 250
                   and not saved['layers'][1].get('animation'))
        ids = {name: name for name in ('floor-a', 'floor-b', 'actor-a', 'actor-b')}
        poses = {str(t): self.check_pose(self.n, ids, t, 'native')
                 for t in (0, 1.5, 6, 12)}
        dump(self.out / 'native-evaluated.json', poses)
        # The same JSON is parsed by the production proc API and schema7 loader.
        self.put(saved)
        reparsed = self.n.get()
        self.check('schema7 JSON save and reload preserves native state',
                   stable_state(saved) == stable_state(reparsed))
        dump(self.out / 'schema7-reloaded.json', reparsed)
        for packaged in (False, True):
            self.o.call('SetCurrentProgramScene', dict(sceneName=self.scene))
            self.n.command('ui-refresh')
            result = self.n.command('project-roundtrip', package=packaged)['ui']
            label = 'package' if packaged else 'json'
            dump(self.out / ('project-' + label + '.json'), result)
            before_entry, after_entry = map(stage_entry, (result['original'], result['restored']))
            before, after = before_entry['settings'], after_entry['settings']
            source_pairs = list(zip(result['original']['sources'], result['restored']['sources']))
            source_map = {old['uuid']: new['uuid'] for old, new in source_pairs}
            layer_pairs = list(zip(before['layers'], after['layers']))
            ordered = (len(result['original']['sources']) == len(result['restored']['sources'])
                       and all(old['id'] == new['id'] for old, new in source_pairs)
                       and len(before['layers']) == len(after['layers']) == 4
                       and [layer['instance_id'] for layer in before['layers']] == list(ids)
                       and all(old['surface_role'] == new['surface_role']
                               and source_map.get(old['uuid']) == new['uuid']
                               for old, new in layer_pairs))
            self.check(label + ' project preserves source and layer correspondence', ordered,
                       dict(sourceMap=source_map,
                            layerPairs=[(old['instance_id'], new['instance_id'])
                                        for old, new in layer_pairs]))
            if not ordered:
                raise RuntimeError('Restored source/layer order cannot establish instance correspondence')
            mapping = {old['instance_id']: new['instance_id'] for old, new in layer_pairs}
            by_original_id = {old['instance_id']: new for old, new in layer_pairs}
            self.check(label + ' project restores schema7 with all fresh instance IDs',
                       after.get('schema_version') == 7 and not after.get('document_error')
                       and len(mapping) == 4
                       and not set(mapping.values()).intersection(ids))
            self.check(label + ' project remaps each insert to its actual floor',
                       all(by_original_id[actor]['parent_instance_id'] == mapping[floor]
                           and by_original_id[actor]['animation_space'] == 'floor_local'
                           for actor, floor in [('actor-a', 'floor-a'), ('actor-b', 'floor-b')])
                       and by_original_id['actor-a']['uuid'] == by_original_id['actor-b']['uuid'])
            restored_spaces = {item['target']['instance_id']: item
                               for item in recipe(after)['motion_spaces']}
            self.check(label + ' project remaps resolved recipe and generated-track owners',
                       all(restored_spaces[mapping[actor]]['parent']['instance_id'] == mapping[floor]
                           for actor, floor in [('actor-a', 'floor-a'), ('actor-b', 'floor-b')])
                       and all(item['target']['instance_id'] in mapping.values()
                               for item in after['presets_instances'][0]['generated_tracks']))
            self.check(label + ' project preserves native key data',
                       all(new['animation'] == old['animation'] for old, new in layer_pairs))
            restored_native = UI(self.n.out, after_entry['name'])
            dump(self.out / ('restored-' + label + '-evaluated.json'),
                 {str(t): self.check_pose(restored_native, mapping, t, label)
                  for t in (0, 1.5, 6, 12)})
        # A disposable invalid input tests real project rejection. The valid
        # authoritative fixture and every pre-existing OBS source stay intact.
        self.o.call('SetCurrentProgramScene', dict(sceneName=self.scene))
        bad_name = self.stage + ' unsupported-old'
        self.o.call('CreateInput', dict(sceneName=self.scene, inputName=bad_name,
                    inputKind='obs_spatial_fx_stage',
                    inputSettings=dict(schema_version=6, layers=[]), sceneItemEnabled=False))
        try:
            bad_native = UI(self.n.out, bad_name)
            invalid = bad_native.get()
            self.check('old stage schema explicitly reports unsupported project',
                       '旧版' in invalid.get('document_error', '') and not invalid.get('layers'), invalid)
            scene_names = {s['sceneName'] for s in self.o.call('GetSceneList')['scenes']}
            valid_before = stable_state(self.n.get())
            rejected = False
            try:
                bad_native.command('project-roundtrip', package=False)
            except RuntimeError:
                rejected = True
            answer = json.loads((self.n.out / 'native-answer.json').read_text(encoding='utf-8-sig'))
            dump(self.out / 'old-project-rejected.json', answer)
            self.check('old project capture rejects before restoring any scene',
                       rejected and '旧版' in answer.get('ui', {}).get('error', '')
                       and scene_names == {s['sceneName'] for s in self.o.call('GetSceneList')['scenes']},
                       answer.get('ui'))
            self.check('old project rejection preserves valid authoritative state',
                       valid_before == stable_state(self.n.get()))
        finally:
            self.o.call('RemoveInput', dict(inputName=bad_name))
        self.n.command('ui-refresh')
        self.n.command('ui-save')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bridge', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    args.out = args.out.resolve()
    args.out.mkdir(parents=True, exist_ok=True)
    observer = OBS()
    original_scene = observer.call('GetCurrentProgramScene')['currentProgramSceneName']
    observer.close()
    probe = None
    try:
        probe = PersistenceProbe(args.bridge.resolve(), args.out)
        probe.run_persistence()
    except Exception:
        if probe:
            probe.check('native persistence acceptance exception', False, traceback.format_exc())
        else:
            dump(args.out / 'checks.json', [dict(name='fixture initialization', status='FAIL',
                                                details=traceback.format_exc())])
    finally:
        if probe:
            try:
                probe.o.call('SetCurrentProgramScene', dict(sceneName=original_scene))
            finally:
                probe.o.close()
    return 1 if probe is None or any(c['status'] == 'FAIL' for c in probe.checks) else 0


if __name__ == '__main__':
    raise SystemExit(main())
