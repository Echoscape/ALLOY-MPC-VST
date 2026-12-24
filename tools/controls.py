#!/usr/bin/env python3
"""Alloy's own knobs, faders and switches. Side A: carved wood, a jewel and leaves that sprout with the value.
Side B: spun iridescent chrome and a neon tube. Original, procedural. Output: assets_controls/*.png"""
import math, os, random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
P=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'); OUT=os.path.join(P,'assets_controls'); os.makedirs(OUT,exist_ok=True)
S=4; K=104; NF=127; A0,A1=math.radians(135),math.radians(405)      # arc from 7:30 round to 4:30
lerp=lambda a,b,t:a+(b-a)*t
mixc=lambda a,b,t:tuple(int(lerp(x,y,t)) for x,y in zip(a,b))
def noise(w,h,sx,sy,seed):
    r=np.random.default_rng(seed); g=(r.random((max(2,h//sy+2),max(2,w//sx+2)))*255).astype('uint8'); return np.asarray(Image.fromarray(g).resize((w,h),Image.BICUBIC),float)/255
def rgba(rgb,a): return Image.fromarray(np.dstack([np.clip(rgb,0,255),np.clip(a,0,1)*255]).astype('uint8'),'RGBA')
def new(w,h): return Image.new('RGBA',(w,h),(0,0,0,0))
def glow(im,rad,gain=1.):
    w,h=im.size; s=im.resize((w//S,h//S),Image.BILINEAR); a=np.asarray(s,float).copy(); a[...,:3]*=a[...,3:]/255.; b=np.stack([np.asarray(Image.fromarray(a[...,c].astype('uint8')).filter(ImageFilter.GaussianBlur(rad)),float) for c in range(4)],-1)
    al=np.maximum(b[...,3:],1e-3); return rgba(b[...,:3]/al*255,np.minimum(1,b[...,3]/255*gain)).resize((w,h),Image.BILINEAR)
def grid(w,h,cx,cy): yy,xx=np.mgrid[0:h,0:w].astype(float); return (xx+.5)/S-cx,(yy+.5)/S-cy
def leaf(d,x,y,L,ang,col,wid=.34):
    if L<1: return
    pts=[]
    for s in(1,-1):
        for i in(range(11) if s>0 else range(10,-1,-1)):
            t=i/10; w=wid*L*math.sin(math.pi*t**.8)*s; l=t*L; pts.append(((x+l*math.cos(ang)-w*math.sin(ang))*S,(y+l*math.sin(ang)+w*math.cos(ang))*S))
    d.polygon(pts,fill=col+(255,)); d.line(pts+[pts[0]],fill=mixc(col,(14,20,8),.6)+(255,),width=S//2+1)
    d.line([x*S,y*S,(x+L*.88*math.cos(ang))*S,(y+L*.88*math.sin(ang))*S],fill=mixc(col,(255,250,200),.45)+(255,),width=S//2+1)

# ---------------------------------------------------------------- side A knob
C=K/2
def wood_base():
    w=K*S; dx,dy=grid(w,w,C,C); r=np.hypot(dx,dy); th=np.arctan2(dy,dx); im=new(w,w)
    sh=np.clip((41-np.hypot(dx-1,dy-3))/9,0,1)*.6; im.alpha_composite(rgba(np.zeros((w,w,3)),sh))
    rim=35+1.1*np.sin(9*th)                                                    # hand-carved, slightly lobed
    n=noise(w,w,46*S//4,5*S//4,3); gr=.5+.5*np.sin(r*3.1+n*4+np.sin(th*3)*1.4); b=np.clip((rim-r)/9,0,1); bev=np.sin(np.clip((rim-r)/11,0,1)*math.pi)
    lit=(-(dx+dy*1.5)/np.maximum(r,1))*.42; v=.42+.24*gr+.18*(n-.5)+lit*(1.0-.5*b)+.14*bev
    col=np.array([44,25,12.])+(np.array([190,124,66.])-np.array([44,25,12.]))*np.clip(v,0,1)[...,None]
    for k in range(18):                                                        # chiselled notches
        a=k/18*2*math.pi; dd=np.abs(np.angle(np.exp(1j*(th-a))))*r; col*=1-(.5*np.exp(-(dd/1.0)**2)*np.clip((r-27)/3,0,1)*np.clip((rim-r)/2,0,1))[...,None]
    im.alpha_composite(rgba(col,np.clip((rim-r)*S/2,0,1)))
    g=np.exp(-((r-24.5)/1.25)**2); gl=.55+.6*(-(dx+dy)/np.maximum(r,1)); im.alpha_composite(rgba(np.array([255,206,116.])*np.clip(gl,.25,1.15)[...,None],g))      # brass inlay
    return im
def jewel(t):
    """glass dome over a glowing seed: warms from deep moss to amber as the value rises"""
    w=K*S; dx,dy=grid(w,w,C,C); r=np.hypot(dx,dy); R=22.6; q=np.clip(r/R,0,1); c0=np.array(mixc((12,58,34),(120,62,10),t),float); c1=np.array(mixc((74,196,112),(255,190,70),t),float)
    k=np.clip(1-np.hypot(dx+2,dy-8)/(R*1.15),0,1)**1.3; n=noise(w,w,9*S,9*S,8); col=c0*.55+(c1-c0*.4)*(k*(.75+.5*n)*(.55+.6*t)+.10)[...,None]; col*=(1-.55*q**5)[...,None]
    col+=255*(np.exp(-((dx+7)**2/60+(dy+12)**2/22))*.55)[...,None]; return rgba(col,np.clip((R-r)*S/2,0,1))
GREENS=[(98,176,78),(136,204,90),(76,146,74),(176,208,92),(222,178,80)]
def knob_a(t,bi,base):
    w=K*S; im=new(w,w); d=ImageDraw.Draw(im); N=17
    d.arc([(C-40)*S,(C-40)*S,(C+40)*S,(C+40)*S],135,405,fill=(92,62,34,255),width=int(1.8*S))                  # the bare twig
    lv=new(w,w); q=ImageDraw.Draw(lv); rn=random.Random(4); lo,hi=(min(.5,t),max(.5,t)) if bi else (0,t)
    if hi-lo>.004: q.arc([(C-40.6)*S,(C-40.6)*S,(C+40.6)*S,(C+40.6)*S],135+270*lo,135+270*hi,fill=(140,214,92,255),width=int(2.8*S))     # the living part of the vine
    for i in range(N):
        u=i/(N-1); col=rn.choice(GREENS); jit=rn.uniform(-.12,.12)
        if bi: e=(t-.5)*2; pos=(u-.5)*2; g=0 if abs(pos)<1e-6 else (min(1,max(0,(abs(e)-abs(pos))*8+1)) if e*pos>0 else 0); g=max(g,1. if abs(pos)<1e-6 else 0)
        else: g=min(1,max(0,(t-u)*(N-1)+1)) if t>0.002 else 0
        a=lerp(A0,A1,u); x,y=C+39.5*math.cos(a),C+39.5*math.sin(a)
        if g<=.02: q.ellipse([(x-1.3)*S,(y-1.3)*S,(x+1.3)*S,(y+1.3)*S],fill=(128,92,50,255)); continue     # a closed bud
        side=1 if i%2 else -1; g=g*g*(3-2*g); leaf(q,x,y,11.5*g,a+side*(.95+jit),mixc((206,226,140),col,g)); 
    im.alpha_composite(glow(lv,3,.55)); im.alpha_composite(base); im.alpha_composite(jewel(t)); im.alpha_composite(lv)
    a=lerp(A0,A1,t); p=new(w,w); z=ImageDraw.Draw(p); x,y=C+3*math.cos(a),C+3*math.sin(a); leaf(z,x,y,19,a,(255,240,190),.20)       # pointer: a pale leaf
    s=new(w,w); s.putalpha(p.split()[3].filter(ImageFilter.GaussianBlur(S*.8)).point(lambda v:int(v*.7))); im.alpha_composite(s); im.alpha_composite(p)
    return im.resize((K,K),Image.LANCZOS)

# ---------------------------------------------------------------- side B knob
PK,CY,VI=(255,95,210),(85,230,255),(154,107,255)
def chrome(rot):
    w=K*S; dx,dy=grid(w,w,C,C); r=np.hypot(dx,dy); th=np.arctan2(dy,dx); im=new(w,w)
    im.alpha_composite(rgba(np.zeros((w,w,3)),np.clip((37-np.hypot(dx-1,dy-3))/8,0,1)*.7))
    body=np.array([26,20,44.])*(1+.9*(-(dx+dy)/np.maximum(r,1)))[...,None]; ridge=1+.45*np.sign(np.sin(36*(th-rot)))*np.clip((r-27)/2,0,1); im.alpha_composite(rgba(body*ridge[...,None],np.clip((31.5-r)*S/2,0,1)))
    a=th-rot*.35; f=np.abs(np.cos(a*2+.6))**5+.55*np.abs(np.cos(a*3-.9))**9; h=.5+.5*np.sin(a*2+1.0); base=np.array((255,52,196))*h[...,None]+np.array((40,214,255))*(1-h[...,None])
    br=1+.10*np.sin(r*9.0)+.05*np.sin(r*23); col=(base*.60+np.array([255,255,255.])*(f*.55)[...,None])*br[...,None]; col*=(1-.25*np.clip(r/25,0,1)**6)[...,None]
    im.alpha_composite(rgba(col,np.clip((25-r)*S/2,0,1))); e=np.exp(-((r-25.6)/.8)**2); im.alpha_composite(rgba(np.array([235,225,255.])*np.clip(.5-.6*(dx+dy)/np.maximum(r,1),.15,1)[...,None],e)); return im
def knob_b(t,bi):
    w=K*S; im=new(w,w); d=ImageDraw.Draw(im); box=lambda r:[(C-r)*S,(C-r)*S,(C+r)*S,(C+r)*S]
    d.arc(box(42),135,405,fill=(44,30,78,255),width=int(5.4*S)); d.arc(box(40.6),135,405,fill=(18,10,36,255),width=int(2.6*S))
    n=new(w,w); q=ImageDraw.Draw(n); lo,hi=(min(.5,t),max(.5,t)) if bi else (0,t); st=max(1,int((hi-lo)*90)); deg=lambda u:135+270*u
    for i in range(st):
        u0,u1=lerp(lo,hi,i/st),lerp(lo,hi,(i+1)/st)
        if u1-u0>1e-4: q.arc(box(40.6),deg(u0)-.4,deg(u1)+.8,fill=mixc(CY,PK,(u0+u1)/2)+(255,),width=int(2.8*S))
    a=lerp(A0,A1,t); hx,hy=C+39.2*math.cos(a),C+39.2*math.sin(a); hc=mixc(CY,PK,t); q.ellipse([(hx-3.2)*S,(hy-3.2)*S,(hx+3.2)*S,(hy+3.2)*S],fill=hc+(255,))
    im.alpha_composite(glow(n,5,1.5)); im.alpha_composite(n)
    z=ImageDraw.Draw(im)
    if hi-lo>.01: z.arc(box(39.7),deg(lo),deg(hi),fill=(255,240,255,210),width=int(.9*S))
    z.ellipse([(hx-1.7)*S,(hy-1.7)*S,(hx+1.7)*S,(hy+1.7)*S],fill=(255,255,255,255)); im.alpha_composite(chrome(a))
    p=new(w,w); z=ImageDraw.Draw(p); u,v=math.cos(a),math.sin(a); pts=[((C+l*u-s*v)*S,(C+l*v+s*u)*S) for l,s in((23.5,0),(13,2.9),(8,0),(13,-2.9))]; z.polygon(pts,fill=(16,8,34,255)); z.line(pts+[pts[0]],fill=hc+(255,),width=S)
    im.alpha_composite(glow(p,2.5,.8)); im.alpha_composite(p); return im.resize((K,K),Image.LANCZOS)

# ---------------------------------------------------------------- faders 248 x 48, switches 64 x 32
FW,FH=248,48; X0,X1=16,232
def wood_tex(w,h,seed): 
    n=noise(w,h,40*S//2,3*S//2,seed); m=noise(w,h,30*S,8*S,seed+1); return np.clip(.35+.55*(n*.6+.4*np.abs(np.sin(m*9))),0,1)
def box_im(w,h,x0,y0,x1,y1,rad): m=Image.new('L',(w,h),0); ImageDraw.Draw(m).rounded_rectangle([x0*S,y0*S,x1*S,y1*S],rad*S,fill=255); return m
def fader_a_static():
    w,h=FW*S,FH*S; im=new(w,h); m=box_im(w,h,6,16,242,33,8); v=wood_tex(w,h,5); yy=np.linspace(0,FH,h)[:,None]; v=v*.8+.22*np.clip((24-yy)/8,-1,1); col=np.array([42,24,12.])+(np.array([150,96,50.])-np.array([42,24,12.]))*np.clip(v,0,1)[...,None]
    im.alpha_composite(rgba(col,np.asarray(m,float)/255)); d=ImageDraw.Draw(im); d.rounded_rectangle([12*S,22*S,236*S,27.5*S],3*S,fill=(16,10,6,255)); d.line([14*S,28*S,234*S,28*S],fill=(196,140,82,150),width=S//2); return im
def cap_a():
    w,h=FW*S,FH*S; c=new(w,h); m=box_im(w,h,FW/2-11,5,FW/2+11,43,6); v=wood_tex(w,h,9); xx=np.linspace(0,FW,w)[None,:]-FW/2; col=np.array([60,34,16.])+(np.array([206,140,76.])-np.array([60,34,16.]))*np.clip(v*.8+.30-np.abs(xx)/26,0,1)[...,None]
    s=new(w,h); s.putalpha(m.filter(ImageFilter.GaussianBlur(3*S)).point(lambda v:int(v*.6))); c.alpha_composite(s); c.alpha_composite(rgba(col,np.asarray(m,float)/255)); d=ImageDraw.Draw(c); d.rounded_rectangle([(FW/2-11)*S,5*S,(FW/2+11)*S,43*S],6*S,outline=(236,186,104,255),width=int(1.2*S)); return c
def fader_a(t,st,cap):
    w,h=FW*S,FH*S; im=st.copy(); x=lerp(X0+4,X1-4,t); lv=new(w,h); d=ImageDraw.Draw(lv); rn=random.Random(2)
    if x>X0+6: d.line([(X0*S,24.7*S),(x*S,24.7*S)],fill=(128,196,86,255),width=int(3*S))
    for i in range(15):
        px=X0+8+i*14.4; g=min(1,max(0,(x-px)/12)); c=rn.choice(GREENS); j=rn.uniform(-.15,.15)
        if g>.03: leaf(d,px,24.7,14*g,(-1 if i%2 else 1)*(.85+j),mixc((206,226,140),c,g))
    im.alpha_composite(glow(lv,3,.5)); im.alpha_composite(lv); im.alpha_composite(cap.transform(cap.size,Image.AFFINE,(1,0,-(x-FW/2)*S,0,1,0)))
    q=ImageDraw.Draw(im); c=mixc((74,196,112),(255,190,70),t); g=new(w,h); ImageDraw.Draw(g).ellipse([(x-5.5)*S,18.5*S,(x+5.5)*S,29.5*S],fill=c+(255,)); im.alpha_composite(glow(g,4,.9)); im.alpha_composite(g); q.ellipse([(x-5.5)*S,18.5*S,(x+5.5)*S,29.5*S],outline=(70,40,14,255),width=S); q.ellipse([(x-3)*S,20*S,(x+.5)*S,23*S],fill=(255,255,240,210)); return im.resize((FW,FH),Image.LANCZOS)
def fader_b(t):
    w,h=FW*S,FH*S; im=new(w,h); d=ImageDraw.Draw(im); x=lerp(X0+4,X1-4,t); d.rounded_rectangle([8*S,17*S,240*S,31*S],7*S,fill=(18,10,36,255),outline=(84,58,140,255),width=int(1.2*S)); n=new(w,h); q=ImageDraw.Draw(n)
    for px in range(X0,int(x)): q.line([(px*S,24*S),((px+1.3)*S,24*S)],fill=mixc(CY,PK,(px-X0)/(X1-X0))+(255,),width=int(4.4*S))
    im.alpha_composite(glow(n,5,1.5)); im.alpha_composite(n)
    if x>X0+5: ImageDraw.Draw(im).line([(X0*S,23.4*S),(x*S,23.4*S)],fill=(255,240,255,200),width=int(1.2*S))
    m=new(w,h); m.putalpha(box_im(w,h,x-11,5,x+11,43,4)); sh=glow(m,3,.8); im.alpha_composite(sh); yy=np.linspace(0,1,h)[:,None]*np.ones((1,w)); band=.5+.5*np.sin(yy*17+1.2); f=np.abs(np.cos(yy*9.5+.4))**6
    col=(np.array(PK)*band[...,None]+np.array(CY)*(1-band[...,None]))*.62+255*(f*.6)[...,None]; im.alpha_composite(rgba(col,np.asarray(box_im(w,h,x-11,5,x+11,43,4),float)/255)); z=ImageDraw.Draw(im); hc=mixc(CY,PK,t)
    z.rounded_rectangle([(x-11)*S,5*S,(x+11)*S,43*S],4*S,outline=(240,232,255,255),width=S); z.rounded_rectangle([(x-1.8)*S,9*S,(x+1.8)*S,39*S],1.8*S,fill=(16,8,34,255),outline=hc+(255,),width=S); return im.resize((FW,FH),Image.LANCZOS)
def switch(side,on):
    w,h=64*S,32*S; im=new(w,h); d=ImageDraw.Draw(im); x=46 if on else 18; col=((255,190,70) if side=='a' else PK) if on else ((70,58,40) if side=='a' else (70,56,110))
    if side=='a': v=wood_tex(w,h,12); c=np.array([42,24,12.])+(np.array([160,104,56.])-np.array([42,24,12.]))*v[...,None]; im.alpha_composite(rgba(c,np.asarray(box_im(w,h,2,3,62,29,12),float)/255)); d=ImageDraw.Draw(im); d.rounded_rectangle([7*S,8*S,57*S,24*S],8*S,fill=(20,34,14,255) if on else (18,11,6,255)); d.rounded_rectangle([2*S,3*S,62*S,29*S],12*S,outline=(236,186,104,220),width=S)
    else: d.rounded_rectangle([3*S,4*S,61*S,28*S],12*S,fill=(46,12,58,255) if on else (18,10,36,255),outline=(PK if on else (84,58,140))+(255,),width=int(1.6*S))
    k=new(w,h); q=ImageDraw.Draw(k); q.ellipse([(x-8.5)*S,7.5*S,(x+8.5)*S,24.5*S],fill=col+(255,)); 
    if on: im.alpha_composite(glow(k,5,1.2))
    im.alpha_composite(k); d=ImageDraw.Draw(im); d.ellipse([(x-8.5)*S,7.5*S,(x+8.5)*S,24.5*S],outline=((90,54,20) if side=='a' else (240,232,255))+(255,),width=S); d.ellipse([(x-5)*S,9.5*S,(x+1)*S,14*S],fill=(255,255,255,150 if on else 60))
    if side=='a' and on: leaf(d,22,21,13,-.9,(136,204,90)); leaf(d,22,21,11,-2.1,(98,176,78))
    return im.resize((64,32),Image.LANCZOS)
def strip(name,f,w,h):
    s=Image.new('RGBA',(w,h*NF)); [s.paste(f(i/(NF-1)),(0,i*h)) for i in range(NF)]; s.save(os.path.join(OUT,name+'.png'))
def main():
    b=wood_base(); strip('knob_uni',lambda t:knob_a(t,0,b),K,K); strip('knob_bi',lambda t:knob_a(t,1,b),K,K); strip('knob_uni_b',lambda t:knob_b(t,0),K,K); strip('knob_bi_b',lambda t:knob_b(t,1),K,K)
    st,cap=fader_a_static(),cap_a(); strip('fader_h_uni',lambda t:fader_a(t,st,cap),FW,FH); strip('fader_h_uni_b',fader_b,FW,FH)
    for s,x in(('a',''),('b','_b')):
        for on in(0,1): switch(s,on).save(os.path.join(OUT,'toggle_%s%s.png'%('on' if on else 'off',x)))
if __name__=='__main__': main()
