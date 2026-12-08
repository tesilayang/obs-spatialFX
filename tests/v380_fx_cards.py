"""Exercise the pinned FX header and nested cards in an isolated OBS instance."""
import argparse
import copy
from pathlib import Path
from v370_probe import Probe


def run(bridge, out):
    probe = Probe(bridge, out)
    native = probe.n
    model = copy.deepcopy(probe.base)
    model['schema_version'] = 8
    for layer in model['layers']:
        layer['fx_stack'] = {'attached': False, 'catalog_revision': 380, 'effects': []}
    probe.put(model)
    native.command('ui-refresh')
    native.command('ui-tab', value=2)
    fold = 'spatial.fx380.generator.fold'
    body = 'spatial.generators380'
    scroll = 'spatial.fx-scroll34'
    filter_id = 'spatial.fx380.enabled-only'
    controls = native.inspect('01-empty.png')
    probe.check('empty page has named import and pinned generator', controls['spatial.fx-add34']['text'] == '导入图层' and controls[fold]['visible'] and not controls[body]['visible'])
    native.click(fold)
    controls = native.inspect('02-inline-generator.png')
    probe.check('generator opens directly below pinned fold', controls[body]['visible'] and controls['spatial.generator380.global.rain.create']['visible'] and controls[body]['y'] >= controls[fold]['y'] + controls[fold]['height'])
    native.click(fold)
    probe.check('second click hides only generator body', not native.inspect()[body]['visible'])
    for layer in model['layers'][:2]:
        layer['fx_stack']['attached'] = True
    probe.put(model)
    native.command('ui-refresh')
    prefix = 'spatial.fx34.wall.'
    for group in [2, 1]:
        native.flag(prefix + 'group' + str(group), True)
    controls = native.inspect('03-stacked-cards.png')
    probe.check('two expanded groups stack in click order above next layer', controls[prefix+'section2']['y'] < controls[prefix+'section1']['y'] < controls['spatial.fx34.floor.card']['y'])
    native.flag(prefix+'FX01.0.enabled', True)
    native.flag(filter_id, True)
    controls = native.inspect('04-filtered-cards.png')
    probe.check('named display filter shows enabled effect and hides unchecked sibling', controls[filter_id]['text']=='仅看已启用' and controls[prefix+'FX01.0.enabled']['visible'] and not controls[prefix+'FX01.1.enabled']['visible'])
    before = native.get()['layers'][0]['fx_stack']
    native.flag(filter_id, False)
    probe.check('display filtering preserves effect state', native.get()['layers'][0]['fx_stack']==before and native.inspect()[prefix+'FX01.1.enabled']['visible'])
    top = controls[fold]['y']
    native.command('ui-scroll', widget=scroll, value=100000)
    controls = native.inspect('05-pinned.png')
    probe.check('scrolling to last layer leaves generator header stationary', controls[scroll]['scroll']>0 and controls[fold]['y']==top)
    native.click(fold)
    controls = native.inspect('06-open-from-bottom.png')
    probe.check('opening from bottom makes generator controls immediately visible', controls[scroll]['scroll']==0 and controls['spatial.generator380.global.rain.create']['visible'])
    native.click(fold)
    native.flag(filter_id,True)
    native.inspect('07-review.png')
    probe.o.close()
    return any(row['status']=='FAIL' for row in probe.checks)


if __name__ == '__main__':
    args = argparse.ArgumentParser()
    args.add_argument('bridge', type=Path)
    args.add_argument('out', type=Path)
    options = args.parse_args()
    raise SystemExit(run(options.bridge, options.out))

