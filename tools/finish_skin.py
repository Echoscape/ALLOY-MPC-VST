#!/usr/bin/env python3
"""After build.py: gives side B its own pink controls and puts the Morph / Color touch pad on the MOTION page."""
import copy, json, os, shutil, subprocess, sys
P=os.path.abspath(os.path.join(os.path.dirname(__file__),'..')); SDK=os.path.join(P,'..','..'); S=os.path.join(P,'build','ECHOSCAPE - VST - Alloy','Plugin Skins')
CTL=os.path.join(P,'assets_controls')                    # drawn by tools/controls.py
sys.path.insert(0,os.path.join(P,'tools'))
from art import NEON
have={}
for n in ('knob_uni','knob_bi','fader_h_uni','toggle_on','toggle_off'):
    if os.path.exists(os.path.join(S,n+'.png')):
        src=os.path.join(CTL,n+('_b.png' if NEON else '.png')); shutil.copy(src,os.path.join(S,n+'.png')); shutil.copy(src,os.path.join(S,n+'_b.png')); have[n+'.png']=n+'_b.png'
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
PINK={'MAIN':(2,3),'LAYER B':(0,1,2,3),'LINKS':(2,3),'ARP':(0,1),'FX':(2,3),'MATRIX':(1,3),'MATRIX 2':(1,3),'PADS':(2,3)}; X=[23,343,663,983]; n=0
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
# ---- 1.3: the cable matrix is the first MATRIX page, the knob pages follow it; PADS gets its live labels ------------
from pads_art import ROW_X,ROW_Y,ROW_W,ICON,CABLE,NCABLE,CORNER,PAD,FACE,UP
for n_ in('page_cables','src_icons','dst_icons','cable'): shutil.copy(os.path.join(P,'assets',n_+'.png'),S)
params=json.load(open(os.path.join(P,'build','params.json'))); params=params.get('params',params) if isinstance(params,dict) else params
ID={p['name']:i for i,p in enumerate(params)}
def bounds(x,y,w,h,focus='No',hide=(),vis='Always'):
    b={"version":2 if hide else 1,"acceptsHWFocus":focus,"showWhenDataModelInvalid":"Hide" if hide or focus=='Yes' else "Show","whenVisible":vis,"boundsType":"Absolute","bounds":'%d %d %d %d'%(x,y,w,h)}
    if hide: b["additionalInvalidatingHandles"]=['NonZero/Parameter %d'%i for i in hide]
    return b
def item(name,type_,data,b,param=None): return {"version":2,"componentData":{"version":1,"name":name,"type":type_,"data":data},"handle remapping":{"version":1,"map":[] if param is None else [{"key":"Data","value":"Parameter %d"%param}]},"bounds":b}
def label(name,b,size,col,param,just='horizontallyCentred verticallyCentred',style='Regular'):
    return item(name,'Label',{"version":1,"textStyle":{"version":1,"font":{"version":1,"name":"Titillium Web","style":style,"height":float(size)},"colour":col,"justification":just,"case":"Original"},"type":"Value","handleName":"Data"},b,param)
def control(key,like,w,h,strip,frames,box,drag=None):        # a film-strip control that opens the same overlay as `like`
    d=copy.deepcopy(next(d for d in defs if d['key']==like)); d['key']=key
    foc=next(c for c in d['value']['componentsData'] if c['componentData']['type']=='Focus'); foc['bounds']['bounds']='0 0 %d %d'%(w,h)
    data={"version":3 if drag else 2,"knobType":"FilmStrip","filmStrip":strip,"numFrames":frames,"invert":False}
    if drag: data["dragOrientation"]=drag
    data["handleName"]="Data"; d['value']['componentsData']=[foc,item('picture','Knob',data,bounds(*box))]; defs.insert(0,d)
control('cableFrom','knobUniMenu',ICON,ICON,'src_icons.png',13,(0,0,ICON,ICON)); control('cableTo','knobUniMenu',ICON,ICON,'dst_icons.png',25,(0,0,ICON,ICON))
control('cableAmount','knobBi',CABLE[0],CABLE[1]+20,'cable.png',NCABLE,(0,10)+CABLE,'Horizontal')
tabs=page['tabs']; mi=next(i for i,t in enumerate(tabs) if t['tabName']=='MATRIX'); cab=copy.deepcopy(tabs[mi]); cd=cab['componentDefinition']; cd['componentsData']=L=[]
for k in ('focussed','unfocussed'): cd['backgroundData'][k]['image']='page_cables.png'
for r in range(8):
    x=ROW_X[r//4]; y=ROW_Y[r%4]; s_,d_,a_=(ID['Mod %d %s'%(r+1,q)] for q in('Source','Dest','Amount')); use=lambda t:{"version":1,"handleName":"Data"}
    L.append(item('Mod %d Source'%(r+1),'cableFrom',use(0),bounds(x+12,y+10,ICON,ICON,'Yes'),s_)); L.append(item('Mod %d Amount'%(r+1),'cableAmount',use(0),bounds(x+(ROW_W-CABLE[0])//2,y+12,CABLE[0],CABLE[1]+20,'Yes',(s_,d_)),a_))
    L.append(item('Mod %d Dest'%(r+1),'cableTo',use(0),bounds(x+ROW_W-12-ICON,y+10,ICON,ICON,'Yes'),d_))
    L.append(label('from text',bounds(x+2,y+97,104,34),24,'fff4efe2',s_)); L.append(label('to text',bounds(x+ROW_W-106,y+97,104,34),24,'fff4efe2',d_)); L.append(label('amount text',bounds(x+ROW_W//2-70,y+97,140,34,hide=(s_,d_)),28,UP,a_))
cab['qlinkBoundsData']=['%d %d %d %d'%b for x in ROW_X for b in((x-4,42,116,577),(x+123,42,495,577))]
for t in tabs[mi:]:
    if t['tabName']=='MATRIX': t['fnKeySubIndex']+=1
    if t['tabName']=='PADS': t['fnKeyIndex']-=1
tabs.insert(mi,cab)
pads=next(t for t in tabs if t['tabName']=='PADS')['componentDefinition']['componentsData']; px,py=PAD[0],PAD[1]; hw,hh=FACE[2]//2,FACE[3]//2
for k,n_ in enumerate(('Top Left','Top Right','Low Left','Low Right')):
    x,y=px+(k%2)*hw,py+(k//2)*hh; pads.append(label('pad '+n_,bounds(x+20,y+hh//2-30,hw-40,44),36,'ffffffff',ID[n_],style='SemiBold')); pads.append(label('pad amount '+n_,bounds(x+20,y+hh//2+14,hw-40,32),26,CORNER[k],ID[n_+' Amt']))
for n_,x,w in(('Pad X',120,134),('Pad Y',346,90),('Pad Press',510,80)): pads.append(label(n_,bounds(px+x,py+PAD[3]-43,w,34),26,'fff4efe2',ID[n_],'left verticallyCentred'))
json.dump(T,open(f,'w'),indent=1)
q=os.path.join(S,'Q-Links.json'); Q=json.load(open(q))
for m in Q['Screen Mode Q-Links']['map']:
    if m['Tab']==4 and m['SubTab']==1: m['Q-Links'].update({'Q-Link 15':1,'Q-Link 11':3,'Q-Link 7':4})      # the knobs beside the pad: Morph, Color, Motion
for m in Q['Screen Mode Q-Links']['map']:
    if m['Tab']==9: m.update(Tab=8,SubTab=2)
    elif m['Tab']==10: m.update(Tab=9)
maps=Q['Screen Mode Q-Links']['map']; at=next(i for i,m in enumerate(maps) if m['Tab']==8); new=copy.deepcopy(maps[at])
for m in maps:
    if m['Tab']==8: m['SubTab']+=1
for r in range(4):                          # left to right: source and amount of rows 1-4, source and amount of rows 5-8
    for c_,n_ in enumerate(('Mod %d Source'%(r+1),'Mod %d Amount'%(r+1),'Mod %d Source'%(r+5),'Mod %d Amount'%(r+5))): new['Q-Links']['Q-Link %d'%(13+c_-4*r)]=ID[n_]
maps.insert(at,new)
json.dump(Q,open(q,'w'),indent=1); print('side B controls:',n)
