"""Scoped installed OBS checks for restored direct FX and light toolbar layout."""
import argparse,copy,time
from pathlib import Path
from v370_probe import Probe,dump,difference

def run(a):
 p=Probe(a.bridge,a.out);p.base['schema_version']=8;p.put(p.base);n=p.n;n.command('ui-refresh');n.command('ui-tab',value=1)
 controls=n.inspect('01-light-toolbar.png');names=['spatial.add-point-light','spatial.add-area-light','spatial.add-spot-light380'];buttons=[controls[k] for k in names];remove=controls['spatial.remove-light']
 p.check('all three light creation buttons share one row',len({b['y'] for b in buttons})==1,buttons)
 p.check('light creation buttons occupy distinct horizontal positions',all(buttons[i]['x']+buttons[i]['width']<=buttons[i+1]['x'] for i in range(2)),buttons)
 p.check('delete light is on a separate row below all creation buttons',remove['y']>=max(b['y']+b['height'] for b in buttons),remove)
 for name,kind in zip(names,[0,1,2]):
  n.click(name);state=n.get();selected=state.get('extra_lights',[])[-1];p.check(name+' creates the requested light type',selected.get('light_type',0)==kind,selected.get('light_type'))
 state=n.get();count=len(state['extra_lights']);n.click('spatial.remove-light',confirm='no');time.sleep(.25);p.check('delete cancellation preserves all test lights',len(n.get()['extra_lights'])==count)
 n.click('spatial.remove-light',confirm='yes');time.sleep(.25);p.check('confirmed delete removes only the selected test light',len(n.get()['extra_lights'])==count-1)
 model=copy.deepcopy(p.base);model['layers']=[copy.deepcopy(p.layers[2])];model.update(camera_x=0,camera_y=0,camera_z=-1500,camera_rx=0,camera_fov=50)
 model['layers'][0].update(parent_instance_id='',surface_role=0,animation_space='world',x=0,y=0,z=0,fx_stack={'attached':True,'catalog_revision':380,'group_states':[{'enabled':False} for _ in range(10)],'effects':[]})
 p.put(model);n.command('ui-refresh');n.command('ui-tab',value=2);prefix='spatial.fx34.actor.'
 for g in [1,2,3,6,9,10]:n.flag(prefix+'group'+str(g),True)
 controls=n.inspect('02-direct-fx.png');p.check('ten category icons are retained',all(prefix+'group'+str(i) in controls for i in range(1,11)) and prefix+'group11' not in controls)
 p.check('all Gaussian and box blur controls have direct names and checkboxes',all(controls[prefix+k+'.enabled']['class']=='QCheckBox' and controls[prefix+k+'.enabled'].get('text') for k in ['FX01.0','FX01.1']))
 p.check('no family mode switchers or add-layer buttons remain',not any(k.startswith(prefix) and (k.endswith('.processor') or k.endswith('.add')) for k in controls))
 raw=p.shot('03-original');n.flag(prefix+'FX01.0.enabled',True);n.number(prefix+'FX01.0.radius',14);blur=p.shot('04-direct-gaussian')
 p.check('direct Gaussian checkbox and radius affect actual stage',difference(raw,blur)>.05,difference(raw,blur))
 n.flag(prefix+'FX01.1.enabled',True);n.number(prefix+'FX01.1.radius',27);state=n.get();effects=state['layers'][0]['fx_stack']['effects'];byid={f['id']:f for f in effects}
 p.check('independent similar effects retain their own values',byid['FX01.0']['enabled'] and byid['FX01.1']['enabled'] and byid['FX01.0']['parameters']['radius']==14 and byid['FX01.1']['parameters']['radius']==27)
 n.flag(prefix+'FX01.1.enabled',False);n.flag(prefix+'FX01.1.enabled',True);p.check('repeated toggles preserve settings without duplicate FX instances',len(n.get()['layers'][0]['fx_stack']['effects'])==2)
 for effect in ['FX03.0','FX04.0','FX04.1','FX12.9','FX15.0']:
  n.flag(prefix+effect+'.enabled',True);info=n.command('ui-inspect')['ui'];entry=next(c for c in info['controls'] if c['name']==prefix+effect+'.parameters')
  p.check(effect+' expands its inline page without a popup window',entry['visible'] and not any(s['class'] in ['QDialog','QMessageBox','QColorDialog','QComboBoxPrivateContainer'] for s in info['surfaces']),info['surfaces'])
 n.command('ui-scroll',widget='spatial.fx-scroll34',target=prefix+'FX15.0.enabled');before=n.inspect()['spatial.fx-scroll34']['scroll'];n.flag(prefix+'FX15.0.enabled',False);after=n.inspect('05-lower-toggle.png')['spatial.fx-scroll34']['scroll']
 p.check('lower FX toggles preserve scroll position',before>0 and abs(after-before)<100,dict(before=before,after=after))
 n.flag(prefix+'FX15.0.enabled',True);n.flag(prefix+'FX02.2.enabled',True);n.flag(prefix+'FX02.3.enabled',True);effects={f['id']:f for f in n.get()['layers'][0]['fx_stack']['effects']};p.check('direct AA selection preserves mutual exclusion',not effects['FX02.2']['enabled'] and effects['FX02.3']['enabled'])
 # Color dialogs remain explicit user actions, with original preview/cancel.
 before=p.shot('06-before-color');n.click('spatial.gradient.choose');n.command('ui-color-set',color='#00ff00');time.sleep(.12);colored=p.shot('07-color-preview')
 p.check('explicit color selection still previews actual output',difference(before,colored)>.05,difference(before,colored))
 n.command('ui-color-cancel');p.check('color cancellation restores the pre-dialog output',difference(before,p.shot('08-color-canceled'))<.02)
 n.command('ui-scroll',widget='spatial.fx-scroll34',target=prefix+'FX01.0.enabled');n.inspect('09-expanded-direct-parameters.png')
 n.command('ui-save');state=n.get();dump(a.out/'saved-state.json',state);p.check('real installed UI edits produce no render failures',state['_metrics']['failures']==0,state['_metrics']);dump(a.out/'runtime.json',dict(version=p.o.call('GetVersion'),video=p.o.call('GetVideoSettings')));p.o.close()
 return any(c['status']=='FAIL' for c in p.checks)

if __name__=='__main__':
 parser=argparse.ArgumentParser();parser.add_argument('bridge',type=Path);parser.add_argument('out',type=Path);raise SystemExit(run(parser.parse_args()))
