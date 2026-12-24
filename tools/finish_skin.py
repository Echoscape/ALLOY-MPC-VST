#!/usr/bin/env python3
"""After build.py: gives side B its own pink controls and puts the Morph / Color touch pad on the MOTION page."""
import copy, json, os, shutil, subprocess, sys
P=os.path.abspath(os.path.join(os.path.dirname(__file__),'..')); SDK=os.path.join(P,'..','..'); S=os.path.join(P,'build','ECHOSCAPE - VST - Alloy','Plugin Skins')
CTL=os.path.join(P,'assets_controls')                    # drawn by tools/controls.py
have={}
for n in ('knob_uni','knob_bi','fader_h_uni','toggle_on','toggle_off'):
    if os.path.exists(os.path.join(S,n+'.png')):
        shutil.copy(os.path.join(CTL,n+'.png'),S); shutil.copy(os.path.join(CTL,n+'_b.png'),S); have[n+'.png']=n+'_b.png'
f=os.path.join(S,'TUI.json'); T=json.load(open(f)); page=T['pageData']; defs=page['componentDefinitions']['localComponentDefinitions']
def swap(o): return {k:swap(v) for k,v in o.items()} if isinstance(o,dict) else [swap(v) for v in o] if isinstance(o,list) else have.get(o,o) if isinstance(o,str) else o
def grow(o):            # Alloy's knobs are 104 px, the kit's are 90: same centre, wherever a knob strip is shown
    if isinstance(o,list): return sum(grow(v) for v in o)
    if not isinstance(o,dict): return 0
    n=sum(grow(v) for v in o.values()); d=o.get('componentData')
    if isinstance(d,dict) and isinstance(d.get('data'),dict) and d['data'].get('filmStrip') in ('knob_uni.png','knob_bi.png'):
        x,y,w,h=[int(float(v)) for v in o['bounds']['bounds'].split()]; assert (w,h)==(90,90),(w,h); o['bounds']['bounds']='%d %d 104 104'%(max(0,x-7),max(0,y-7)); n+=1
    return n
print('knobs resized:',grow(defs))
kinds=['knobUni','knobBi','knobUniMenu','faderUni','faderBi','toggle']; names=set()
if any(d['key'].endswith('B_') for d in defs): sys.exit('already finished: rebuild first')
for d in list(defs):
    if d['key'] in kinds: e=swap(copy.deepcopy(d)); e['key']=d['key']+'B_'; defs.insert(defs.index(d)+1,e); names.add(d['key'])
PINK={'MAIN':(2,3),'LAYER B':(0,1,2,3),'LINKS':(2,3),'ARP':(0,1),'FX':(2,3),'MATRIX':(1,3),'MATRIX 2':(1,3)}; X=[23,343,663,983]; n=0
for t in page['tabs']:
    cols=PINK.get(t['tabName'],()) if t['fnKeySubIndex']==0 else ()
    for c in t['componentDefinition']['componentsData']:
        cd=c['componentData']; x=int(float(c['bounds']['bounds'].split()[0]))
        if cd['type'] in names and x in X and X.index(x) in cols: cd['type']+='B_'; n+=1
    if t['tabName']=='MOTION':
        t['componentDefinition']['componentsData'].append({"version":2,"componentData":{"version":1,"name":"Morph / Color pad","type":"XYPad","data":{"version":1,"xPositionHandle":"X","yPositionHandle":"Y","image":"puck.png"}},
          "handle remapping":{"version":1,"map":[{"key":"X","value":"Parameter 1"},{"key":"Y","value":"Parameter 3"}]},
          "bounds":{"version":1,"acceptsHWFocus":"No","showWhenDataModelInvalid":"Hide","whenVisible":"Always","boundsType":"Absolute","bounds":"663 45 598 559"}})
    if t['tabName']=='MATRIX 2': t.update(tabName='MATRIX',fnKeyIndex=t['fnKeyIndex']-1,fnKeySubIndex=1)       # rows 5-8: press MATRIX again
json.dump(T,open(f,'w'),indent=1)
q=os.path.join(S,'Q-Links.json'); Q=json.load(open(q))
for m in Q['Screen Mode Q-Links']['map']:
    if m['Tab']==4 and m['SubTab']==1: m['Q-Links'].update({'Q-Link 15':1,'Q-Link 11':3,'Q-Link 7':4})      # the knobs beside the pad: Morph, Color, Motion
for m in Q['Screen Mode Q-Links']['map']:
    if m['Tab']==9: m.update(Tab=8,SubTab=2)
json.dump(Q,open(q,'w'),indent=1); print('side B controls:',n)
