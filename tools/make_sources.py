#!/usr/bin/env python3
"""Build Alloy's 12 factory sources. Acoustic: CC0 recordings (VSCO-2-CE, VCSL). Synth: rendered here."""
import warnings; warnings.filterwarnings('ignore')
import subprocess, io, os, struct, sys, re, shutil
import numpy as np
from scipy.io import wavfile
from scipy.signal import resample_poly, butter, sosfilt, fftconvolve
SR=44100
OUT=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','Content','Sources')
VSCO,VCSL='/tmp/VSCO-2-CE','/tmp/VCSL'
rng=np.random.default_rng(7)
hz=lambda n:440*2**((n-69)/12)

def git(repo,path):
    b=subprocess.run(['git','-C',repo,'show','HEAD:'+path],capture_output=True,check=True).stdout
    sr,x=wavfile.read(io.BytesIO(b))
    k=x.dtype.kind; x=x.astype(np.float64)
    if k=='i': x/=2**(31 if x.max()>40000 or x.min()<-40000 else 15)
    if x.ndim==1: x=x[:,None]
    if sr!=SR:
        g=np.gcd(sr,SR); x=resample_poly(x,SR//g,sr//g,axis=0)
    return x
def detect(x,lo=30,hi=3000):
    m=x.mean(1); e=np.convolve(m**2,np.ones(2048),'same'); p=int(np.argmax(e)); 
    s=m[p+1500:p+1500+16384]
    if len(s)<8192: s=m[p:p+16384]
    s=s*np.hanning(len(s)); F=np.fft.rfft(s,65536*2); ac=np.fft.irfft(abs(F)**2); ac/=ac[0]
    n=len(s); w=np.correlate  # window comp
    h=np.hanning(n); W=np.fft.irfft(abs(np.fft.rfft(h,65536*2))**2); W/=W[0]
    a=int(SR/hi); b=min(int(SR/lo),n//2); r=ac[a:b]/np.maximum(W[a:b],.05)
    mx=r.max(); 
    for i in range(1,len(r)-1):
        if r[i]>.9*mx and r[i]>=r[i-1] and r[i]>r[i+1]:
            d=(r[i-1]-r[i+1])/(2*(r[i-1]-2*r[i]+r[i+1])); return SR/(a+i+d),mx
    return SR/(a+int(np.argmax(r))),mx
def retune(x,ratio):
    n=int(len(x)/ratio); t=np.arange(n)*ratio
    return np.stack([np.interp(t,np.arange(len(x)),c) for c in x.T],1)
def trim(x,thr=.012):
    m=abs(x).max(1); i=int(np.argmax(m>thr*m.max())); i=max(0,i-60); x=x[i:].copy(); f=min(60,len(x)); x[:f]*=np.linspace(0,1,f)[:,None]; return x
def fadeout(x,sec):
    n=min(len(x),int(sec*SR)); x=x[:n].copy(); f=int(min(n*.4,SR*1.0)); x[-f:]*=(np.cos(np.linspace(0,np.pi,f))*.5+.5)[:,None]; return x
def loopify(x,start,length,xf=.6):
    """crossfaded loop: returns x cut at loop end, loopstart, loopend"""
    s=int(start*SR); L=int(length*SR); X=int(xf*SR); e=s+L
    if e>len(x)-50: 
        e=len(x)-50; s=e-L
        if s<X: s=X+1
    y=x[:e].copy(); t=np.linspace(0,np.pi/2,X)[:,None]
    y[e-X:e]=x[e-X:e]*np.cos(t)+x[s-X:s]*np.sin(t)
    return y,s,e
def save(folder,note,x,loop=None,peak=.8):
    d=os.path.join(OUT,folder); os.makedirs(d,exist_ok=True)
    y=np.clip(x,-1,1); q=np.round(y*32767+rng.uniform(-.5,.5,y.shape)).clip(-32768,32767).astype('<i2').tobytes()
    ch=x.shape[1]; fmt=struct.pack('<HHIIHH',1,ch,SR,SR*2*ch,2*ch,16)
    lr=b''; 
    if loop: lr=struct.pack('<IIIIII',0,0,loop[0],loop[1],0,0)
    sm=struct.pack('<9I',0,0,int(1e9/SR),note,0,0,0,1 if loop else 0,0)+lr
    ck=lambda i,b:i+struct.pack('<I',len(b))+b+(b'\0' if len(b)&1 else b'')
    body=b'WAVE'+ck(b'fmt ',fmt)+ck(b'smpl',sm)+ck(b'data',q)
    open(os.path.join(d,'%03d.wav'%note),'wb').write(b'RIFF'+struct.pack('<I',len(body))+body)
def rms_norm(x,target=.16):
    m=x[:SR].mean(1); r=np.sqrt((m**2).mean())+1e-9; x=x*target/r; p=abs(x).max(); return x*(.9/p) if p>.9 else x

def near(x,f):   # strongest partial within a semitone of the labelled note (inharmonic tines fool autocorrelation)
    m=x.mean(1)[2000:2000+32768]; F=abs(np.fft.rfft(m*np.hanning(len(m)),1<<19)); fr=np.fft.rfftfreq(1<<19,1/SR)
    w=(fr>f/2**(1/12))&(fr<f*2**(1/12)); return float(fr[w][np.argmax(F[w])]),1.0
def acoustic(folder,repo,files,sec,loop=None,stereo=False,label=None):
    for f in files:
        x=trim(git(repo,f)); f0,c=detect(x)
        if label is not None:
            q=re.search(r'_([A-G]#?)(-?\d)_',os.path.basename(f)); f0,c=near(x,hz(['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'].index(q[1])+12*(int(q[2])+label)))
        note=int(round(69+12*np.log2(f0/440)))
        nm=re.search(r'_([A-G]#?)(-?\d)_',os.path.basename(f)); 
        if nm:
            pc=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'].index(nm[1]); cand=[pc+12*(int(nm[2])+k) for k in (1,2)]
            if note%12 not in(pc,(pc+1)%12,(pc-1)%12): print('  !pitch',f,round(f0,1),note); continue
            if min(abs(note-c) for c in cand)>1: print('  !oct',f,note,cand)
        cents=100*(69+12*np.log2(f0/440)-note)
        if nm and note%12!=pc: note+= 1 if (note+1)%12==pc else -1; cents=100*(69+12*np.log2(f0/440)-note)
        x=retune(x,2**(-cents/1200)) if abs(cents)<120 else x
        if not stereo: x=x.mean(1,keepdims=True)
        elif x.shape[1]==1: x=np.repeat(x,2,1)
        lp=None
        if loop: x,s,e=loopify(x,*loop); lp=(s,e)
        else: x=fadeout(x,sec)
        save(folder,note,rms_norm(x),lp); print(folder,note,'%.1fHz conf %.2f cents %+.0f'%(f0,c,cents),'%.2fs'%(len(x)/SR))

NOTES=[36,43,50,57,64,71,78,85]
def saw(f,n,ph,det=0):  # additive band-limited via harmonics table
    t=np.arange(n)/SR; k=np.arange(1,int(min(300,18000/f))+1); y=np.zeros(n)
    for h in k: y+=np.sin(2*np.pi*h*(f*t+ph))/h
    return y*.6
def synth():
    N=int(3.2*SR)
    for n in NOTES:
        f=hz(n); 
        # periodic loop: all partials snapped to loop length of 2 s => seamless
        s,e=int(1.0*SR),int(3.0*SR); q=lambda fr:round(fr*2)/2
        t=np.arange(e)/SR
        def partials(fr,amps,phs): 
            y=np.zeros(e)
            for a,h,p in zip(amps,fr,phs):
                if h<19000 and a>1e-4: y+=a*np.sin(2*np.pi*(q(h)*t+p))
            return y
        att=lambda ms:1-np.exp(-t/(ms/1000))
        # Choir Ah: many detuned voices with vowel formants
        def formant(fr): return sum(g*np.exp(-.5*((fr-c)/b)**2) for c,b,g in((730,110,1),(1150,130,.6),(2700,220,.28),(3500,300,.14)))+.012
        L=[];
        for ch in range(2):
            y=np.zeros(e)
            for v in range(6):
                d=2**(rng.normal(0,9)/1200); hs=np.arange(1,int(min(60,8000/f))+1)*f*d
                y+=partials(hs,[formant(h)/((i+1)**.55) for i,h in enumerate(hs)],rng.random(len(hs)))
            b=sosfilt(butter(2,[600,4500],'band',fs=SR,output='sos'),rng.normal(0,1,e+SR))[SR:]
            L.append(y*att(120)+b*.006)
        x=np.stack(L,1); b0=int(.3*SR); tt=np.linspace(0,np.pi/2,b0)[:,None]; save('07 Choir Ah',n,rms_norm(x,.13),(s,e))
        # Super Saw
        L=[]
        for ch in range(2):
            y=np.zeros(e)
            for d in (-19,-12,-6,0,6,12,19): 
                hs=np.arange(1,int(min(180,17000/f))+1)*f*2**((d+rng.normal(0,1.5))/1200); y+=partials(hs,1/np.arange(1,len(hs)+1),np.full(len(hs),0)+np.arange(1,len(hs)+1)*rng.random())
            L.append(y)
        save('08 Super Saw',n,rms_norm(np.stack(L,1)*att(3)[:,None],.15),(s,e))
        # Pulse Lead: 25% pulse + octave
        hs=np.arange(1,int(min(200,17000/f))+1)
        y=partials(hs*f,2*np.sin(np.pi*hs*.25)/(np.pi*hs),np.full(len(hs),.25))+.6*partials(hs*f*2**(7/1200),2*np.sin(np.pi*hs*.42)/(np.pi*hs),np.full(len(hs),.25))
        save('09 Pulse Lead',n,rms_norm((y*att(2))[:,None],.15),(s,e))
        # Vapor Pad: slow detuned triangle-ish partials, soft highs, octave shimmer
        L=[]
        for ch in range(2):
            y=np.zeros(e)
            for d,o,g in((-9,1,1),(8,1,1),(-5,.5,.6),(6,2,.35),(0,3,.18)):
                hs=np.arange(1,int(min(40,9000/(f*o)))+1)*f*o*2**((d+rng.normal(0,2))/1200); y+=g*partials(hs,np.exp(-hs/1600)/np.arange(1,len(hs)+1)**.8,rng.random(len(hs)))
            L.append(y)
        save('11 Vapor Pad',n,rms_norm(np.stack(L,1)*att(250)[:,None],.15),(s,e))
        # Chip Square: 4-bit stepped 50% square through 1-bit character
        ph=(q(f)*t)%1; y=np.zeros(e); ks=np.arange(1,int(min(300,18000/f))+1,2); y=partials(ks*f,1/ks,np.zeros(len(ks))); y+= .35*partials(ks*f*2,np.sin(np.pi*ks*.125)/ks,np.zeros(len(ks)))
        save('12 Chip Square',n,rms_norm((y*(1-.35*(1-np.exp(-t/.05))))[:,None],.15),(s,e))
        # FM Keys: decaying two-op pairs, one-shot
        T=int(4*SR); t2=np.arange(T)/SR; d=1.6*(60/n)**.8
        m=np.sin(2*np.pi*f*t2)*1.4*np.exp(-t2/d); m2=np.sin(2*np.pi*f*14*t2)*np.exp(-t2/.18)*(.5 if f*14<15000 else 0)
        y=np.sin(2*np.pi*f*t2+m)*np.exp(-t2/(d*1.5))+.35*np.sin(2*np.pi*f*t2+m2)*np.exp(-t2/.7)
        w=np.stack([y*(1+.12*np.sin(2*np.pi*4.5*t2)),y*(1-.12*np.sin(2*np.pi*4.5*t2))],1); w[:40]*=np.linspace(0,1,40)[:,None]
        save('10 FM Keys',n,rms_norm(fadeout(w,4),.16))
if __name__=='__main__':
    shutil.rmtree(OUT,ignore_errors=True)
    P='Keys/Upright Piano/Player_dyn2_rr1_%03d.wav'
    acoustic('01 Soft Piano',VSCO,[P%i for i in(4,8,12,16,20,24,28,32,36)],5.0)
    K='Idiophones/Plucked Idiophones/Kalimba, Tanzania/MBira3_pluck_Main_%s_50_100_rr2.wav'
    acoustic('02 Kalimba',VCSL,[K%i for i in('G2_k15','C#3_k16','G3_k6','C#4_k5','G4_k22','C#5_k24')],3.0,label=2)
    acoustic('03 Strings',VSCO,['Strings/Cello Section/susvib/susvib_%s_v1_1.wav'%i for i in('C1','G1','D2','A2')]+['Strings/Violin Section/susVib/VlnEns_susVib_%s_v1.wav'%i for i in('D3','A3','E4','B4')],5,loop=(1.6,1.6,.7),stereo=True)
    acoustic('04 Flute',VSCO,['Woodwinds/Flute/susvib/LDFlute_susvib_%s_v1_1.wav'%i for i in('C3','E3','A3','E4','A4','E5','A5')],4,loop=(1.4,1.2,.5))
    acoustic('05 Harp',VSCO,['Strings/Harp/KSHarp_%s.wav'%i for i in('E1_f','B1_mf','F2_mf','C3_mf','G3_mf','D4_mf','A4_mf','E5_mf','B5_mf')],3.5)
    acoustic('06 Glass',VCSL,['Idiophones/Friction Idiophones/Wine Glasses/Sustains/Slow/glass%s_Main.wav'%i for i in('1_D#4_Slow_1','2_F#4_Slow_1','3_A#4_Slow_1','4_D5_Slow_2')],5,loop=(3.0,2.0,.9),stereo=True)
    synth()
