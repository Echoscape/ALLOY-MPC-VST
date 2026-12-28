#!/usr/bin/env python3
"""Splits the finished build into one zip per MPC generation, plus the source zip."""
import json, os, zipfile
P=os.path.abspath(os.path.join(os.path.dirname(__file__),'..')); N='ECHOSCAPE - VST - Alloy'; B=os.path.join(P,'build',N); O=os.path.join(P,'dist'); os.makedirs(O,exist_ok=True)
G={'Gen1':('arm32','file64','MPC X, X SE, Live, Live II, One, One+, Key 61, Key 37 and Force'),'Gen2':('arm64','file32','MPC Live III, XL, One Gen 2 and Key 37 Gen 2')}
HOW="""ALLOY 1.3 by ECHOSCAPE - {g} build
For: {who}
Needs: MPC OS 3.10.1 or later

INSTALL
1. On the MPC: Preferences > Enhancements. Turn on Enable Enhancements and External Plugin Support.
2. On a USB drive or SD card, make a folder named exactly: VST2 Plugins
3. Copy the whole folder "{n}" into it.
4. Put the drive in the MPC. Alloy is listed under External Plugins.

YOUR OWN SOUNDS
Copy WAVs into: {n}/Content/My Sounds
- One WAV is one sound. The pitch comes from the MPC root note, then the note in the file name, then detection.
  If it plays in the wrong key, set A Root or B Root on the layer page.
- A folder of WAVs named by note (C2.wav, C3.wav) becomes one sound spread across the keys.
- Up to 83 sounds, 30 seconds each. They appear after the 12 factory sounds. Reload Alloy to see new files.

MORPHING FROM THE PADS
ARP page > MPE button > MPE On. Slide a finger on an MPCe pad to morph that note; press harder to brighten it.
Without MPE, pad pressure brightens and the mod wheel morphs.

PAD CORNERS (MPC Live III and XL, the MPCs with MPCe pads)
PADS page > MPCe Pads On. Each corner of every pad then does its own job, and the page shows the corner you hit.
Hit keeps the corner you struck. Slide blends between corners as your finger moves.
MPE must also be on for the track. On other MPCs leave it Off: nothing else changes.
"""
for g,(arch,drop,who) in G.items():
    with zipfile.ZipFile(os.path.join(O,'Alloy-1.3-MPC-%s.zip'%g),'w',zipfile.ZIP_DEFLATED) as z:
        for r,_,fs in os.walk(B):
            for f in sorted(fs):
                full=os.path.join(r,f); rel=os.path.join(N,os.path.relpath(full,B))
                if f.endswith('.so') and arch not in f: continue
                if rel==os.path.join(N,'plugin.json'): j=json.load(open(full)); j.pop(drop,None); z.writestr(rel,json.dumps(j,indent=2)); continue
                z.write(full,rel)
        z.writestr('INSTALL.txt',HOW.format(g=g,who=who,n=N)); z.write(os.path.join(P,'CREDITS.txt'),'CREDITS.txt'); z.write(os.path.join(P,'CREDITS.txt'),N+'/CREDITS.txt')
with zipfile.ZipFile(os.path.join(O,'Alloy-1.3-source.zip'),'w',zipfile.ZIP_DEFLATED) as z:
    for r,ds,fs in os.walk(P):
        ds[:]=[d for d in ds if d not in('build','dist','releases','.git','__pycache__')]
        for f in fs: z.write(os.path.join(r,f),os.path.join('Alloy',os.path.relpath(os.path.join(r,f),P)))
for f in sorted(os.listdir(O)): print(f,'%.1f MB'%(os.path.getsize(os.path.join(O,f))/1e6))
