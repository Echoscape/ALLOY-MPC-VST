#!/usr/bin/env python3
"""Draws all of Alloy's artwork (original, procedural) in one look: 'neon' (cyan, violet, pink) or 'wood' (carved wood, leaves, gold)."""
import math, os, random, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,os.path.join(HERE,'..','..','..','tools'))
import skin_art as A
OUT=os.path.join(HERE,'..','assets'); BR=os.path.join(HERE,'..','browser_images'); os.makedirs(OUT,exist_ok=True); os.makedirs(BR,exist_ok=True)
LOOK=os.environ.get('ALLOY_LOOK','neon'); NEON=LOOK=='neon'
# side A, side B and the two accents; SHARD colours the ornaments; UP / DOWN are the two directions of a matrix cable
if NEON: SIDE_A,SIDE_B,ACC1,ACC2='ff55e6ff','ffff5fd2','ffb79bff','ff7fa0ff'; SHARD=[SIDE_A,SIDE_B,'ff9a6bff']; UP,DOWN=SIDE_B,SIDE_A
else: SIDE_A,SIDE_B,ACC1,ACC2='ff8fd66a','ffff9a5c','ffffc76b','ffd6dc86'; SHARD=[SIDE_A,ACC1,SIDE_B]; UP,DOWN=ACC1,SIDE_A
STYLE='b' if NEON else 'a'        # panel style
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
def ornament(img,pts,seed,scale=1.):
    """decoration along a path: glass shards in the neon look, a vine in the wood look"""
    if NEON: xs,ys=zip(*pts); shards(img,(min(xs),min(ys),max(xs),max(ys)),int(4*len(pts)*scale),seed)
    else: vine(img,pts,seed,scale)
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
        x,y=r.uniform(box[0],box[2]),r.uniform(box[1],box[3]); s=r.uniform(8,24); a=r.uniform(0,6.28); c=A.rgba(r.choice(SHARD))[:3]
        p=[((x+s*q*math.cos(a+b))*S,(y+s*q*math.sin(a+b))*S) for b,q in((0,1.4),(2.1,.7),(3.6,.8))]; d.polygon(p,outline=c+(230,),fill=c+(34,),width=3)
    ov=ov.resize(img.size,Image.LANCZOS); img.alpha_composite(ov.filter(ImageFilter.GaussianBlur(7))); img.alpha_composite(ov)
def edge(img,box,n,seed):
    """decoration along the long side of a box"""
    x0,y0,x1,y1=box
    if NEON: shards(img,box,n,seed)
    elif x1-x0>y1-y0: vine(img,[(x1+10-(x1-x0+10)*i/4,(24,10,30,8,22)[i]) for i in range(5)],seed,.9)
    else: vine(img,[((x0+x1)/2+(-8,8,-6,8)[i],y1+20-(y1-y0)*i/3) for i in range(4)],seed,.8)
def background(seed,horizon=.52): return toimg(neon(W,H,seed,horizon)*.95 if NEON else wood(W,H,seed)*.62)
def panels(img,items):
    """items: (rect,title,colour,side) drawn with the SDK canvas so they line up with the Q-Link boxes"""
    c=A.Canvas(img.width,img.height)
    for rect,title,col,side in items:
        side=side if side=='p' else STYLE; x,y,w,h=rect; c.panel(rect,radius=16 if side!='b' else 8,fill='d8161009' if side=='a' else 'd80b0718' if side=='b' else 'ff0d0c12' if side=='p' else 'dc0d0c12',outline=A.with_alpha(col,150),width=2 if side!='b' else 1.6,shadow=8,top_light='26ffffff')
        if title: c.text(title,x+12,y-27,19,col,'SemiBold','la',spacing=1.5)
    img.alpha_composite(c.image()); return img
def titlebar(img,side):   # darken behind the panel titles so they always read
    g=Image.new('RGBA',img.size,(0,0,0,0)); d=ImageDraw.Draw(g)
    for y in range(44): d.line([0,y,img.width,y],fill=(4,4,8,int(190*(1-(y/44)**3))))
    img.alpha_composite(g); return img
C=A.column_rect
def pages():
    im=background(3); ornament(im,[(-10,640),(40,470),(18,300),(60,120),(20,-10)],1,1.1); ornament(im,[(0,30),(110,16),(230,34),(340,10),(450,26)],4,.9); ornament(im,[(330,640),(350,560),(332,470),(356,430)],6,.8)
    edge(im,(930,0,1280,40),16,2); edge(im,(1250,40,1280,620),12,3); titlebar(im,0)
    c=[(C(0),'SIDE A',SIDE_A,'a'),(C(3),'SIDE B',SIDE_B,'b'),(A.span_rect(1,2,0,2),None,ACC1,'p'),(A.span_rect(1,1,3,3),None,SIDE_A,'a'),(A.span_rect(2,2,3,3),None,ACC2,'b')]
    panels(im,c); k=A.Canvas(W,H); k.text('ALLOY',640,-2,38,'fffff1d2','Bold','ma',spacing=12,glow=5); im.alpha_composite(k.image()); im.save(os.path.join(OUT,'page_main.png'))
    im=background(21); ornament(im,[(-10,20),(200,10),(420,30),(660,8),(900,28),(1120,10),(1290,26)],8,1.); ornament(im,[(320,640),(334,430),(320,250),(336,60)],9,.8); ornament(im,[(962,640),(970,400),(958,200),(972,30)],10,.8); titlebar(im,0)
    panels(im,[(C(0),'SOURCE',SIDE_A,'a'),(C(1),'TONE',ACC1,'a'),(C(2),'FILTER + SAMPLE',SIDE_A,'a'),(C(3),'ENVELOPE',ACC1,'a')]); im.save(os.path.join(OUT,'page_a.png'))
    im=background(5,.40); edge(im,(0,0,1280,36),40,5); edge(im,(312,40,332,620),9,6); edge(im,(952,40,972,620),9,7); titlebar(im,1)
    panels(im,[(C(0),'SOURCE',SIDE_B,'b'),(C(1),'TONE',ACC2,'b'),(C(2),'FILTER + SAMPLE',SIDE_B,'b'),(C(3),'ENVELOPE',ACC2,'b')]); im.save(os.path.join(OUT,'page_b.png'))
    im=background(11); ornament(im,[(-10,30),(150,12),(320,30),(470,12)],12,.9); edge(im,(900,0,1280,34),18,13); titlebar(im,0)
    panels(im,[(C(0),'LFO',SIDE_A,'a'),(C(1),'MOTION',ACC1,'a'),(A.span_rect(2,3,0,3),'TOUCH PAD',ACC2,'b')])
    k=A.Canvas(W,H); x,y,w,h=XY; 
    for i in range(1,8): k.line([(x+w*i/8,y+8),(x+w*i/8,y+h-8)],A.with_alpha(ACC2,38) if i!=4 else A.with_alpha(ACC2,80),1); k.line([(x+8,y+h*i/8),(x+w-8,y+h*i/8)],A.with_alpha(SIDE_B,38) if i!=4 else A.with_alpha(SIDE_B,80),1)
    k.glow(x+w*.12,y+h*.5,170,SIDE_A,.40); k.glow(x+w*.88,y+h*.5,190,SIDE_B,.40)
    k.text('A',x+20,y+h/2,34,SIDE_A,'Bold','lm'); k.text('B',x+w-20,y+h/2,34,SIDE_B,'Bold','rm'); k.text('BRIGHT',x+w/2,y+12,18,'d0f4efe2','SemiBold','ma',spacing=2); k.text('DARK',x+w/2,y+h-12,18,'d0f4efe2','SemiBold','md',spacing=2)
    im.alpha_composite(k.image()); im.save(os.path.join(OUT,'page_motion.png'))
    im=background(17); ornament(im,[(-10,20),(170,34),(330,10),(520,28)],14,.9); edge(im,(800,0,1280,34),24,15); titlebar(im,0)
    panels(im,[(C(0),'MORPH MOVES',SIDE_A,'a'),(C(1),'BY HOW MUCH',ACC1,'a'),(C(2),'MORPH MOVES',ACC2,'b'),(C(3),'BY HOW MUCH',SIDE_B,'b')]); im.save(os.path.join(OUT,'page_links.png'))
    for f,title,sd in(('page_matrix','LFO 2',41),('page_matrix2','QUICK',43)):       # patch cables run from source to destination to amount
        im=background(sd); ornament(im,[(-10,20),(150,32),(330,10),(500,26)],sd,.9); edge(im,(820,0,1280,34),22,sd+1); titlebar(im,0)
        panels(im,[(C(0),'SOURCE',SIDE_A,'a'),(C(1),'GOES TO',ACC2,'b'),(C(2),'AMOUNT',ACC1,'a'),(C(3),title,SIDE_B,'b')]); k=A.Canvas(W,H)
        for r in range(4):
            y=A.SLOT_Y[r]+53
            for x,c1,c2 in((322,SIDE_A,ACC2),(642,ACC2,ACC1)):
                k.line([(x-15,y),(x+9,y)],c1,4,glow=7); k.polygon([(x+7,y-8),(x+19,y),(x+7,y+8)],fill=c2); k.dot(x-15,y,4.5,c1)
        im.alpha_composite(k.image()); im.save(os.path.join(OUT,f+'.png'))
    im=background(9,.62); px=Image.new('RGBA',im.size,(0,0,0,0)); d=ImageDraw.Draw(px); r=random.Random(3)
    for i in range(80): 
        gx=i*16; hh=int(3+3*math.sin(i*.35)+r.random()*3); d.rectangle([gx,40-hh*4,gx+13,44],fill=A.rgba(SIDE_B if i%3 else ACC2)[:3]+(170,))
    im.alpha_composite(px); titlebar(im,1); panels(im,[(C(0),'ARP',ACC2,'b'),(C(1),'PATTERN',SIDE_B,'b'),(C(2),'STEP MORPH',ACC1,'m'),(C(3),'PLAY',SIDE_A,'a')]); im.save(os.path.join(OUT,'page_arp.png'))
    im=background(23); ornament(im,[(-10,26),(140,10),(300,32)],16,.9); edge(im,(960,0,1280,34),18,17); titlebar(im,0)
    panels(im,[(C(0),'SIDE A',SIDE_A,'a'),(C(1),'DELAY',ACC1,'a'),(C(2),'REVERB',ACC2,'b'),(C(3),'SIDE B',SIDE_B,'b')]); im.save(os.path.join(OUT,'page_fx.png'))
XY=(A.SLOT_X[2],A.SLOT_Y[0],598,559)
PW,PH,NF=536,336,16
def portal(m,w=PW,h=PH,S=2):
    """the portal at morph m: the light inside goes from side A's colour to side B's, and the ring turns with it"""
    yy,xx=np.mgrid[0:h*S,0:w*S].astype(float); cx,cy=w*S/2,h*S/2; dx,dy=(xx-cx)/S,(yy-cy)/S; r=np.hypot(dx,dy); th=np.arctan2(dy,dx); R=112.
    A1,A2,B1,B2=(np.array(v,float) for v in(((16,58,150),(90,230,255),(128,30,190),(255,120,220)) if NEON else ((40,92,48),(196,224,110),(120,48,18),(255,176,84))))
    arm=.5+.5*np.sin(3*th+r*lerp(.050,.085,m)-m*5.2); arm2=.5+.5*np.sin(5*th-r*.06+m*7); tex=noise(w*S,h*S,60,60,31)
    v=np.clip(arm**lerp(1.5,3,m)*.8+arm2**4*.35+.18*(tex-.5),0,1.2); inside=np.clip((R-r)/3,0,1); core=np.exp(-(r/34)**2)
    C1=A1*(1-m)+B1*m; C2=A2*(1-m)+B2*m; ga,gb=(np.array(A.rgba(q)[:3],float)*.7 for q in(SIDE_A,SIDE_B))
    pal=C1*v[...,None]*1.05+C2*(v**3)[...,None]*.75+np.array([255,244,220.])*(core*.85)[...,None]
    edge=np.clip(np.minimum(np.minimum(xx,w*S-xx),np.minimum(yy,h*S-yy))/S/40,0,1); bg=np.array([13,12,18.])+(ga*(1-m)+gb*m)*(np.exp(-((r-R)/46)**2)*.33*edge)[...,None]
    im=toimg(bg*(1-inside[...,None])+pal*inside[...,None])
    ov=Image.new('RGBA',im.size,(0,0,0,0)); d=ImageDraw.Draw(ov); a_,b_=(0,255) if NEON else (255,0); shape=1 if NEON else 0
    def ring(rad,wd,col): d.ellipse([cx-rad*S,cy-rad*S,cx+rad*S,cy+rad*S],outline=col,width=int(wd*S))
    ring(R+13,15,(92,60,32,a_)); 
    for k in range(5): ring(R+12-k*2.7,.9,(158,110,62,int(a_*.7)))
    ring(R+14,1.6,(224,178,96,a_))
    gl=Image.new('RGBA',im.size,(0,0,0,0)); g=ImageDraw.Draw(gl)
    for rad,wd,col in((R+13,4,(255,95,210)),(R+4,2.4,(85,230,255)),(R+20,1.6,(154,107,255))): g.ellipse([cx-rad*S,cy-rad*S,cx+rad*S,cy+rad*S],outline=col+(b_,),width=int(wd*S))
    rn=random.Random(5)
    for k in range(34):                                     # shards or leaves, changing colour with the morph
        t=k/34; ang=t*6.283+rn.uniform(-.06,.06)+m*.5; rad=R+14+rn.uniform(-4,8); L=rn.uniform(26,44)*(1-.2*shape); x,y=cx/S+rad*math.cos(ang),cy/S+rad*math.sin(ang); dir_=ang+(1.15 if k%2 else .45)
        lf=leaf_pts(x,y,L,dir_,.30); q=[(x,y)]*0; tip=(x+L*math.cos(dir_),y+L*math.sin(dir_)); md=(x+.45*L*math.cos(dir_),y+.45*L*math.sin(dir_)); wv=.26*L
        dia=[]; nL=len(lf)//2
        for i in range(len(lf)):
            s=1 if i<nL else -1; u=(i/(nL-1)) if i<nL else 1-((i-nL)/(nL-1)); wd=wv*(u/.45 if u<.45 else (1-u)/.55)*s; dia.append((x+u*L*math.cos(dir_)-wd*math.sin(dir_),y+u*L*math.sin(dir_)+wd*math.cos(dir_)))
        P=[(q0*S,q1*S) for q0,q1 in(dia if NEON else lf)]
        c1=rn.choice([(85,230,255),(60,150,255),(127,160,255)] if NEON else [(98,162,76),(126,188,88),(74,132,70),(150,190,84)]); c2=rn.choice([(255,95,210),(200,90,255),(154,107,255)] if NEON else [(214,120,56),(236,168,72),(190,84,48),(204,170,82)]); mix=tuple(int(lerp(p,q2,m)) for p,q2 in zip(c1,c2)); fa=60 if NEON else 255
        d.polygon(P,fill=mix+(fa,)); d.line(P+[P[0]],fill=(mix if NEON else tuple(p//2 for p in mix))+(255,),width=int(1.5*S)); d.line([(x*S,y*S),(tip[0]*S,tip[1]*S)],fill=tuple(min(255,int(p*1.25)) for p in mix)+(80 if NEON else 200,),width=S)
        if NEON: g.line(P+[P[0]],fill=mix+(230,),width=int(1.6*S))
    im.alpha_composite(ov); small=gl.resize((w,h),Image.BILINEAR).filter(ImageFilter.GaussianBlur(5)).resize(im.size,Image.BILINEAR); im.alpha_composite(small); im.alpha_composite(gl)
    # one cycle of the blended wave: soft and round on side A, a hard pulse on side B
    wv=Image.new('RGBA',im.size,(0,0,0,0)); q=ImageDraw.Draw(wv); pts=[]
    for i in range(361):
        u=i/360; s1=math.sin(6.283*2*u)*.8+.18*math.sin(6.283*4*u+.6); s2=math.tanh(9*math.sin(6.283*2*u+.0))*.72; env=math.sin(math.pi*u)**.35; pts.append((cx+(u-.5)*2*96*S,cy-lerp(s1,s2,m)*42*S*env))
    q.line(pts,fill=(10,8,14,170),width=int(9*S),joint='curve'); q.line(pts,fill=tuple(int(lerp(p,z,m)) for p,z in zip((255,240,200),(225,255,255)))+(255,),width=int(3.6*S),joint='curve')
    im.alpha_composite(wv.resize((w,h)).filter(ImageFilter.GaussianBlur(4)).resize(im.size)); im.alpha_composite(wv)
    k=ImageDraw.Draw(im); f=A.font(30*S,'Bold')
    k.text((22*S,cy),'A',font=f,fill=A.rgba(SIDE_A)[:3]+(int(lerp(255,90,m)),),anchor='lm'); k.text((w*S-22*S,cy),'B',font=f,fill=A.rgba(SIDE_B)[:3]+(int(lerp(90,255,m)),),anchor='rm')
    return im.resize((w,h),Image.LANCZOS).convert('RGB')
def strip():
    s=Image.new('RGB',(PW,PH*NF)); [s.paste(portal(i/(NF-1)),(0,i*PH)) for i in range(NF)]; s.save(os.path.join(OUT,'portal.png'))
    p=Image.new('RGBA',(144,144),(0,0,0,0)); d=ImageDraw.Draw(p); d.ellipse([20,20,124,124],outline=A.rgba(SIDE_A)[:3]+(255,),width=9); d.ellipse([46,46,98,98],fill=(255,244,220,255),outline=A.rgba(SIDE_B)[:3]+(255,),width=7)
    g=p.filter(ImageFilter.GaussianBlur(10)); g.alpha_composite(p); g.resize((72,72),Image.LANCZOS).save(os.path.join(OUT,'puck.png'))
def tile():
    w,h=270,110; S=3; im=toimg(neon(w*S,h*S,3) if NEON else wood(w*S,h*S,3)*.8)
    pl=np.asarray(portal(.5,PW,PH).resize((int(PW*.36*S),int(PH*.36*S)),Image.LANCZOS)); ph,pw=pl.shape[:2]; yy,xx=np.mgrid[0:ph,0:pw]; r=np.hypot(xx-pw/2,yy-ph/2)/(.36*S); mask=Image.fromarray((np.clip((150-r)/10,0,1)*255).astype('uint8'))
    im.paste(Image.fromarray(pl).convert('RGBA'),((w*S-pw)//2,(h*S-ph)//2-9*S),mask); full=im.copy()
    d=ImageDraw.Draw(im); g=Image.new('RGBA',im.size,(0,0,0,0)); ImageDraw.Draw(g).text((w*S/2,h*S-20*S),'ALLOY',font=A.font(26*S,'Bold'),fill=(0,0,0,255),anchor='mm',stroke_width=5*S,stroke_fill=(0,0,0,220)); im.alpha_composite(g.filter(ImageFilter.GaussianBlur(3*S)))
    d.text((w*S/2,h*S-20*S),'ALLOY',font=A.font(26*S,'Bold'),fill=(255,241,210,255),anchor='mm',stroke_width=S,stroke_fill=(30,16,20,255)); im.resize((w,h),Image.LANCZOS).convert('RGB').save(os.path.join(BR,'soundsmode.png'))
    A.track_edit_icon(full.convert('RGB'),os.path.join(BR,'trackedit.png'))
if __name__=='__main__': pages(); strip(); tile()
