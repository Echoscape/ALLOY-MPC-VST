#!/usr/bin/env python3
"""Draws all of Alloy's artwork (original, procedural): carved wood and leaves on side A, neon chrome on side B."""
import math, os, random, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,os.path.join(HERE,'..','..','..','tools'))
import skin_art as A
OUT=os.path.join(HERE,'..','assets'); BR=os.path.join(HERE,'..','browser_images'); os.makedirs(OUT,exist_ok=True); os.makedirs(BR,exist_ok=True)
LEAF,GOLD,BARK='ff8fd66a','ffffc76b','ff5a3d22'; PINK,CYAN,VIO='ffff5fd2','ff55e6ff','ff9a6bff'
W,H=1280,628
def lerp(a,b,t): return a+(b-a)*t
def noise(w,h,sx,sy,seed):
    r=np.random.default_rng(seed); g=(r.random((max(2,h//sy+2),max(2,w//sx+2)))*255).astype('uint8')
    return np.asarray(Image.fromarray(g).resize((w,h),Image.BICUBIC),float)/255
def wood(w,h,seed):
    y=np.linspace(0,1,h)[:,None]; warp=noise(w,h,260,90,seed)*2.6+noise(w,h,90,40,seed+1)*.5
    ring=.5+.5*np.sin((y*13+warp)*6.283); fine=noise(w,h,70,2,seed+2)
    v=.42+.33*ring*.6+.35*(fine-.5); base=np.array([58,36,20.]); hi=np.array([122,80,42.])
    return np.clip(base+(hi-base)*v[...,None],0,255)
def neon(w,h,seed,horizon=.52):
    yy,xx=np.mgrid[0:h,0:w].astype(float); u=yy/h; c=np.zeros((h,w,3)); top=np.array([14,8,38.]); mid=np.array([60,14,86.])
    t=np.clip(u/horizon,0,1)[...,None]; c=top+(mid-top)*t**2.2; f=u>horizon
    d=np.clip((u-horizon)/(1-horizon),1e-3,1); z=1/d; cx=(xx/w-.5)*z*7; gx=np.exp(-((cx-np.round(cx))/(.018*z*1.0))**2); gz=z*2.2; gy=np.exp(-((gz-np.round(gz))/(.05*z**1.25*.6))**2)
    g=np.clip(gx+gy,0,1)*np.clip(d*3,0,1); fl=np.array([12,6,30.]); col=np.array([235,70,205.])*(1-d[...,None]*.6)+np.array([60,200,240.])*d[...,None]*.6
    fc=fl+col*(g*.55)[...,None]; c=np.where(f[...,None],fc,c); c+=np.array([255,90,200.])*(np.exp(-((u-horizon)/.02)**2)*.35)[...,None]; return np.clip(c,0,255)
def toimg(a): return Image.fromarray(np.clip(a,0,255).astype('uint8')).convert('RGBA')
def canvas_from(img):
    c=A.Canvas(img.width,img.height); c._base=None
    lay=c.layer(); return c,img
def leaf_pts(x,y,L,ang,wid=.32,n=14):
    p=[]
    for s in(1,-1):
        rg=range(n+1) if s>0 else range(n,-1,-1)
        for i in rg:
            t=i/n; w=wid*L*math.sin(math.pi*t**.8)*s; lx=t*L; p.append((x+lx*math.cos(ang)-w*math.sin(ang),y+lx*math.sin(ang)+w*math.cos(ang)))
    return p
def vine(img,pts,seed,scale=1.,alpha=255):
    S=2; ov=Image.new('RGBA',(img.width*S,img.height*S),(0,0,0,0)); d=ImageDraw.Draw(ov); r=random.Random(seed); P=[]
    for i in range(len(pts)-1):
        for k in range(24):
            t=k/24; p0=pts[max(0,i-1)];p1=pts[i];p2=pts[i+1];p3=pts[min(len(pts)-1,i+2)]
            P.append(tuple(.5*((2*p1[j])+(-p0[j]+p2[j])*t+(2*p0[j]-5*p1[j]+4*p2[j]-p3[j])*t*t+(-p0[j]+3*p1[j]-3*p2[j]+p3[j])*t**3) for j in(0,1)))
    for i in range(len(P)-1): d.line([P[i][0]*S,P[i][1]*S,P[i+1][0]*S,P[i+1][1]*S],fill=(104,74,38,alpha),width=int(5*S*scale*(1-.6*i/len(P)))+1)
    for i in range(6,len(P),7):
        a=math.atan2(P[i][1]-P[i-1][1],P[i][0]-P[i-1][0]); side=1 if (i//7)%2 else -1; ang=a+side*r.uniform(.6,1.1); L=r.uniform(26,46)*scale
        col=r.choice([(86,150,70),(112,176,82),(66,124,66),(150,190,84),(196,164,78)]); pp=[(x*S,y*S) for x,y in leaf_pts(P[i][0],P[i][1],L,ang)]
        d.polygon(pp,fill=col+(alpha,),outline=tuple(int(q*.55) for q in col)+(alpha,)); hx,hy=P[i][0]+L*.9*math.cos(ang),P[i][1]+L*.9*math.sin(ang)
        d.line([P[i][0]*S,P[i][1]*S,hx*S,hy*S],fill=tuple(min(255,int(q*1.35)) for q in col)+(alpha,),width=2)
    ov=ov.resize(img.size,Image.LANCZOS); sh=Image.new('RGBA',img.size,(0,0,0,0)); sh.putalpha(ov.split()[3].point(lambda v:int(v*.6)))
    img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(5)),(3,4) if False else (0,0)); img.alpha_composite(ov)
def shards(img,box,n,seed):
    S=2; r=random.Random(seed); ov=Image.new('RGBA',(img.width*S,img.height*S),(0,0,0,0)); d=ImageDraw.Draw(ov)
    for _ in range(n):
        x,y=r.uniform(box[0],box[2]),r.uniform(box[1],box[3]); s=r.uniform(8,24); a=r.uniform(0,6.28); c=A.rgba(r.choice([PINK,CYAN,VIO]))[:3]
        p=[((x+s*q*math.cos(a+b))*S,(y+s*q*math.sin(a+b))*S) for b,q in((0,1.4),(2.1,.7),(3.6,.8))]; d.polygon(p,outline=c+(230,),fill=c+(34,),width=3)
    ov=ov.resize(img.size,Image.LANCZOS); img.alpha_composite(ov.filter(ImageFilter.GaussianBlur(7))); img.alpha_composite(ov)
def panels(img,items):
    """items: (rect,title,colour,side) drawn with the SDK canvas so they line up with the Q-Link boxes"""
    c=A.Canvas(img.width,img.height)
    for rect,title,col,side in items:
        x,y,w,h=rect; c.panel(rect,radius=16 if side!='b' else 8,fill='d8161009' if side=='a' else 'd80b0718' if side=='b' else 'ff0d0c12' if side=='p' else 'dc0d0c12',outline=A.with_alpha(col,150),width=2 if side!='b' else 1.6,shadow=8,top_light='26ffffff')
        if title: c.text(title,x+12,y-27,19,col,'SemiBold','la',spacing=1.5)
    img.alpha_composite(c.image()); return img
def titlebar(img,side):   # darken behind the panel titles so they always read
    g=Image.new('RGBA',img.size,(0,0,0,0)); d=ImageDraw.Draw(g)
    for y in range(44): d.line([0,y,img.width,y],fill=(4,4,8,int(190*(1-(y/44)**3))))
    img.alpha_composite(g); return img
def split(seed=3):      # wood left, neon right, melting together in the middle
    a=wood(W,H,seed)*.62; b=neon(W,H,seed)*.95; xx=np.linspace(0,1,W)[None,:]; n=noise(W,H,60,50,9)-.5; t=np.clip((xx-.5+n*.16)/.10+.5,0,1)[...,None]; t=t*t*(3-2*t)
    e=np.exp(-((t-.5)/.22)**2)*np.array([255,190,120.])*.35; return toimg(a*(1-t)+b*t+e)
C=A.column_rect
def pages():
    im=split(); vine(im,[(-10,640),(40,470),(18,300),(60,120),(20,-10)],1,1.1); vine(im,[(0,30),(110,16),(230,34),(340,10),(450,26)],4,.9); vine(im,[(330,640),(350,560),(332,470),(356,430)],6,.8)
    shards(im,(930,0,1280,40),16,2); shards(im,(1250,40,1280,620),12,3); titlebar(im,0)
    c=[(C(0),'SIDE A',LEAF,'a'),(C(3),'SIDE B',PINK,'b'),(A.span_rect(1,2,0,2),None,GOLD,'p'),(A.span_rect(1,1,3,3),None,LEAF,'a'),(A.span_rect(2,2,3,3),None,CYAN,'b')]
    panels(im,c); k=A.Canvas(W,H); k.text('ALLOY',640,-2,38,'fffff1d2','Bold','ma',spacing=12,glow=5); im.alpha_composite(k.image()); im.save(os.path.join(OUT,'page_main.png'))
    im=toimg(wood(W,H,21)*.6); vine(im,[(-10,20),(200,10),(420,30),(660,8),(900,28),(1120,10),(1290,26)],8,1.); vine(im,[(320,640),(334,430),(320,250),(336,60)],9,.8); vine(im,[(962,640),(970,400),(958,200),(972,30)],10,.8); titlebar(im,0)
    panels(im,[(C(0),'SOURCE',LEAF,'a'),(C(1),'TONE',GOLD,'a'),(C(2),'FILTER + SAMPLE',LEAF,'a'),(C(3),'ENVELOPE',GOLD,'a')]); im.save(os.path.join(OUT,'page_a.png'))
    im=toimg(neon(W,H,5,.40)); shards(im,(0,0,1280,36),40,5); shards(im,(312,40,332,620),9,6); shards(im,(952,40,972,620),9,7); titlebar(im,1)
    panels(im,[(C(0),'SOURCE',PINK,'b'),(C(1),'TONE',CYAN,'b'),(C(2),'FILTER + SAMPLE',PINK,'b'),(C(3),'ENVELOPE',CYAN,'b')]); im.save(os.path.join(OUT,'page_b.png'))
    im=split(11); vine(im,[(-10,30),(150,12),(320,30),(470,12)],12,.9); shards(im,(900,0,1280,34),18,13); titlebar(im,0)
    panels(im,[(C(0),'LFO',LEAF,'a'),(C(1),'MOTION',GOLD,'a'),(A.span_rect(2,3,0,3),'TOUCH PAD',CYAN,'b')])
    k=A.Canvas(W,H); x,y,w,h=XY; 
    for i in range(1,8): k.line([(x+w*i/8,y+8),(x+w*i/8,y+h-8)],'2655e6ff' if i!=4 else '5055e6ff',1); k.line([(x+8,y+h*i/8),(x+w-8,y+h*i/8)],'26ff5fd2' if i!=4 else '50ff5fd2',1)
    k.glow(x+w*.12,y+h*.5,170,'ff6fae4a',.40); k.glow(x+w*.88,y+h*.5,190,'ffd13aa8',.40)
    k.text('A',x+20,y+h/2,34,LEAF,'Bold','lm'); k.text('B',x+w-20,y+h/2,34,PINK,'Bold','rm'); k.text('BRIGHT',x+w/2,y+12,18,'d0f4efe2','SemiBold','ma',spacing=2); k.text('DARK',x+w/2,y+h-12,18,'d0f4efe2','SemiBold','md',spacing=2)
    im.alpha_composite(k.image()); im.save(os.path.join(OUT,'page_motion.png'))
    im=split(17); vine(im,[(-10,20),(170,34),(330,10),(520,28)],14,.9); shards(im,(800,0,1280,34),24,15); titlebar(im,0)
    panels(im,[(C(0),'MORPH MOVES',LEAF,'a'),(C(1),'BY HOW MUCH',GOLD,'a'),(C(2),'MORPH MOVES',CYAN,'b'),(C(3),'BY HOW MUCH',PINK,'b')]); im.save(os.path.join(OUT,'page_links.png'))
    for f,title,sd in(('page_matrix','LFO 2',41),('page_matrix2','QUICK',43)):       # patch cables run from source to destination to amount
        im=split(sd); vine(im,[(-10,20),(150,32),(330,10),(500,26)],sd,.9); shards(im,(820,0,1280,34),22,sd+1); titlebar(im,0)
        panels(im,[(C(0),'SOURCE',LEAF,'a'),(C(1),'GOES TO',CYAN,'b'),(C(2),'AMOUNT',GOLD,'a'),(C(3),title,PINK,'b')]); k=A.Canvas(W,H)
        for r in range(4):
            y=A.SLOT_Y[r]+53
            for x,c1,c2 in((322,LEAF,CYAN),(642,CYAN,GOLD)):
                k.line([(x-15,y),(x+9,y)],c1,4,glow=7); k.polygon([(x+7,y-8),(x+19,y),(x+7,y+8)],fill=c2); k.dot(x-15,y,4.5,c1)
        im.alpha_composite(k.image()); im.save(os.path.join(OUT,f+'.png'))
    im=toimg(neon(W,H,9,.62)*.9); px=Image.new('RGBA',im.size,(0,0,0,0)); d=ImageDraw.Draw(px); r=random.Random(3)
    for i in range(80): 
        gx=i*16; hh=int(3+3*math.sin(i*.35)+r.random()*3); d.rectangle([gx,40-hh*4,gx+13,44],fill=A.rgba(PINK if i%3 else CYAN)[:3]+(170,))
    im.alpha_composite(px); titlebar(im,1); panels(im,[(C(0),'ARP',CYAN,'b'),(C(1),'PATTERN',PINK,'b'),(C(2),'STEP MORPH',GOLD,'m'),(C(3),'PLAY',LEAF,'a')]); im.save(os.path.join(OUT,'page_arp.png'))
    im=split(23); vine(im,[(-10,26),(140,10),(300,32)],16,.9); shards(im,(960,0,1280,34),18,17); titlebar(im,0)
    panels(im,[(C(0),'SIDE A',LEAF,'a'),(C(1),'DELAY',GOLD,'a'),(C(2),'REVERB',CYAN,'b'),(C(3),'SIDE B',PINK,'b')]); im.save(os.path.join(OUT,'page_fx.png'))
XY=(A.SLOT_X[2],A.SLOT_Y[0],598,559)
PW,PH,NF=536,336,16
def portal(m,w=PW,h=PH,S=2):
    """the portal at morph m: a leafy wooden ring that turns into a neon one"""
    yy,xx=np.mgrid[0:h*S,0:w*S].astype(float); cx,cy=w*S/2,h*S/2; dx,dy=(xx-cx)/S,(yy-cy)/S; r=np.hypot(dx,dy); th=np.arctan2(dy,dx); R=112.
    A1,A2=np.array([40,92,48.]),np.array([236,190,96.]); B1,B2=np.array([128,30,190.]),np.array([70,225,255.])
    arm=.5+.5*np.sin(3*th+r*lerp(.050,.085,m)-m*5.2); arm2=.5+.5*np.sin(5*th-r*.06+m*7); tex=noise(w*S,h*S,60,60,31)
    v=np.clip(arm**lerp(1.5,3,m)*.8+arm2**4*.35+.18*(tex-.5),0,1.2); inside=np.clip((R-r)/3,0,1); core=np.exp(-(r/34)**2)
    mid=max(0,1-abs(2*m-1)); C1=(A1*(1-m)+B1*m)*(1-.75*mid)+np.array([176,58,58.])*.75*mid; C2=(A2*(1-m)+B2*m)*(1-.75*mid)+np.array([255,150,96.])*.75*mid   # through ember, not grey
    pal=C1*v[...,None]*1.05+C2*(v**3)[...,None]*.75+np.array([255,244,220.])*(core*.85)[...,None]
    edge=np.clip(np.minimum(np.minimum(xx,w*S-xx),np.minimum(yy,h*S-yy))/S/40,0,1); bg=np.array([13,12,18.])+(np.array([120,150,60.])*(1-m)+np.array([200,50,190.])*m+np.array([110,30,0.])*mid)*(np.exp(-((r-R)/46)**2)*.33*edge)[...,None]
    im=toimg(bg*(1-inside[...,None])+pal*inside[...,None])
    ov=Image.new('RGBA',im.size,(0,0,0,0)); d=ImageDraw.Draw(ov); a_=int(255*min(1,(1-m)*1.6)); b_=int(255*min(1,m*1.6)); c0=(cx,cy)
    def ring(rad,wd,col): d.ellipse([cx-rad*S,cy-rad*S,cx+rad*S,cy+rad*S],outline=col,width=int(wd*S))
    ring(R+13,15,(92,60,32,a_)); 
    for k in range(5): ring(R+12-k*2.7,.9,(158,110,62,int(a_*.7)))
    ring(R+14,1.6,(224,178,96,a_))
    gl=Image.new('RGBA',im.size,(0,0,0,0)); g=ImageDraw.Draw(gl)
    for rad,wd,col in((R+13,4,(255,95,210)),(R+4,2.4,(85,230,255)),(R+20,1.6,(154,107,255))): g.ellipse([cx-rad*S,cy-rad*S,cx+rad*S,cy+rad*S],outline=col+(b_,),width=int(wd*S))
    rn=random.Random(5)
    for k in range(34):                                     # leaves that sharpen into shards
        t=k/34; ang=t*6.283+rn.uniform(-.06,.06)+m*.5; rad=R+14+rn.uniform(-4,8); L=rn.uniform(26,44)*(1-.2*m); x,y=cx/S+rad*math.cos(ang),cy/S+rad*math.sin(ang); dir_=ang+(1.15 if k%2 else .45)
        lf=leaf_pts(x,y,L,dir_,.30); q=[(x,y)]*0; tip=(x+L*math.cos(dir_),y+L*math.sin(dir_)); md=(x+.45*L*math.cos(dir_),y+.45*L*math.sin(dir_)); wv=.26*L
        dia=[]; nL=len(lf)//2
        for i in range(len(lf)):
            s=1 if i<nL else -1; u=(i/(nL-1)) if i<nL else 1-((i-nL)/(nL-1)); wd=wv*(u/.45 if u<.45 else (1-u)/.55)*s; dia.append((x+u*L*math.cos(dir_)-wd*math.sin(dir_),y+u*L*math.sin(dir_)+wd*math.cos(dir_)))
        P=[(lerp(p[0],e[0],m)*S,lerp(p[1],e[1],m)*S) for p,e in zip(lf,dia)]
        c1=rn.choice([(98,162,76),(126,188,88),(74,132,70),(204,170,82)]); c2=A.rgba(rn.choice([PINK,CYAN,VIO]))[:3]; em=max(0,1-abs(2*m-1))*.6; mix=tuple(int(lerp(p,q2,m)*(1-em)+e*em) for p,q2,e in zip(c1,c2,(255,132,96))); fa=int(lerp(255,60,m))
        d.polygon(P,fill=mix+(fa,)); d.line(P+[P[0]],fill=tuple(int(lerp(p*.5,q2,m)) for p,q2 in zip(c1,c2))+(255,),width=int(1.5*S)); d.line([(x*S,y*S),(tip[0]*S,tip[1]*S)],fill=tuple(min(255,int(p*1.25)) for p in mix)+(int(200*(1-m*.6)),),width=S)
        if m>.05: g.line(P+[P[0]],fill=c2+(int(b_*.9),),width=int(1.6*S))
    im.alpha_composite(ov); small=gl.resize((w,h),Image.BILINEAR).filter(ImageFilter.GaussianBlur(5)).resize(im.size,Image.BILINEAR); im.alpha_composite(small); im.alpha_composite(gl)
    # one cycle of the blended wave: soft and round on side A, a hard pulse on side B
    wv=Image.new('RGBA',im.size,(0,0,0,0)); q=ImageDraw.Draw(wv); pts=[]
    for i in range(361):
        u=i/360; s1=math.sin(6.283*2*u)*.8+.18*math.sin(6.283*4*u+.6); s2=math.tanh(9*math.sin(6.283*2*u+.0))*.72; env=math.sin(math.pi*u)**.35; pts.append((cx+(u-.5)*2*96*S,cy-lerp(s1,s2,m)*42*S*env))
    q.line(pts,fill=(10,8,14,170),width=int(9*S),joint='curve'); q.line(pts,fill=tuple(int(lerp(p,z,m)) for p,z in zip((255,240,200),(225,255,255)))+(255,),width=int(3.6*S),joint='curve')
    im.alpha_composite(wv.resize((w,h)).filter(ImageFilter.GaussianBlur(4)).resize(im.size)); im.alpha_composite(wv)
    k=ImageDraw.Draw(im); f=A.font(30*S,'Bold')
    k.text((22*S,cy),'A',font=f,fill=(143,214,106,int(lerp(255,90,m))),anchor='lm'); k.text((w*S-22*S,cy),'B',font=f,fill=(255,95,210,int(lerp(90,255,m))),anchor='rm')
    return im.resize((w,h),Image.LANCZOS).convert('RGB')
def strip():
    s=Image.new('RGB',(PW,PH*NF)); [s.paste(portal(i/(NF-1)),(0,i*PH)) for i in range(NF)]; s.save(os.path.join(OUT,'portal.png'))
    p=Image.new('RGBA',(144,144),(0,0,0,0)); d=ImageDraw.Draw(p); d.ellipse([20,20,124,124],outline=(85,230,255,255),width=9); d.ellipse([46,46,98,98],fill=(255,244,220,255),outline=(255,95,210,255),width=7)
    g=p.filter(ImageFilter.GaussianBlur(10)); g.alpha_composite(p); g.resize((72,72),Image.LANCZOS).save(os.path.join(OUT,'puck.png'))
def tile():
    w,h=270,110; S=3; a=wood(w*S,h*S,3)*.8; b=neon(w*S,h*S,3); t=np.clip((np.linspace(0,1,w*S)[None,:]-.5)/.12+.5,0,1)[...,None]; im=toimg(a*(1-t)+b*t)
    pl=np.asarray(portal(.5,PW,PH).resize((int(PW*.36*S),int(PH*.36*S)),Image.LANCZOS)); ph,pw=pl.shape[:2]; yy,xx=np.mgrid[0:ph,0:pw]; r=np.hypot(xx-pw/2,yy-ph/2)/(.36*S); mask=Image.fromarray((np.clip((150-r)/10,0,1)*255).astype('uint8'))
    im.paste(Image.fromarray(pl).convert('RGBA'),((w*S-pw)//2,(h*S-ph)//2-9*S),mask); full=im.copy()
    d=ImageDraw.Draw(im); g=Image.new('RGBA',im.size,(0,0,0,0)); ImageDraw.Draw(g).text((w*S/2,h*S-20*S),'ALLOY',font=A.font(26*S,'Bold'),fill=(0,0,0,255),anchor='mm',stroke_width=5*S,stroke_fill=(0,0,0,220)); im.alpha_composite(g.filter(ImageFilter.GaussianBlur(3*S)))
    d.text((w*S/2,h*S-20*S),'ALLOY',font=A.font(26*S,'Bold'),fill=(255,241,210,255),anchor='mm',stroke_width=S,stroke_fill=(30,16,20,255)); im.resize((w,h),Image.LANCZOS).convert('RGB').save(os.path.join(BR,'soundsmode.png'))
    A.track_edit_icon(full.convert('RGB'),os.path.join(BR,'trackedit.png'))
if __name__=='__main__': pages(); strip(); tile()
