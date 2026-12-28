#!/usr/bin/env python3
"""Draws the MPCe pad page and the cable matrix (1.3), in the same look as tools/art.py."""
import math, os
from PIL import Image, ImageDraw, ImageFilter
import art as G
from art import A, SIDE_A, SIDE_B, ACC1, ACC2, UP, DOWN, W, H, OUT, C
CREAM='fff4efe2'
CORNER=[SIDE_A,ACC2,ACC1,SIDE_B]                                    # top left, top right, low left, low right
PAD=(343,45,598,408); FACE=(0,0,598,356)                        # the picture on the page, and the pad face inside it
# the cable page: two columns of four rows; finish_skin.py places the controls with the same numbers
ROW_X=[13,649]; ROW_Y=[38,186,334,482]; ROW_W,ROW_H=618,138; ICON=84; CABLE=(360,60); NCABLE=41
SRC=['Off','LFO 1','LFO 2','Mod Env','A Envelope','B Envelope','Velocity','Key','Random','Alternate','Pressure','Slide','Mod Wheel']

def pads_page():
    im=G.background(29); G.ornament(im,[(-10,24),(150,34),(330,12),(500,28)],31,.9); G.edge(im,(820,0,1280,34),22,33); G.titlebar(im,0)
    G.panels(im,[(C(0),'LEFT CORNERS',SIDE_A,'a'),(A.span_rect(1,2,0,2),'MPCe PAD',CREAM,'p'),(A.span_rect(1,1,3,3),None,ACC1,'a'),(A.span_rect(2,2,3,3),None,ACC2,'b'),(C(3),'RIGHT CORNERS',SIDE_B,'b')])
    im.save(os.path.join(OUT,'page_pads.png'))
def pad_frame(state):
    """state 0 off, 1 ready, 2..5 a corner is held"""
    w,h=PAD[2],PAD[3]; c=A.Canvas(w,h,A.rgba('ff0d0c12')); x0,y0,fw,fh=FACE; gap=8; m=10; qw=(fw-2*m-gap)/2; qh=(fh-2*m-gap)/2
    for k in range(4):
        x=x0+m+(k%2)*(qw+gap); y=y0+m+(k//2)*(qh+gap); lit=state==k+2; col=CORNER[k]
        if lit: c.glow(x+qw/2,y+qh/2,qw*.72,col,.75)
        c.panel((x,y,qw,qh),radius=22,fill=A.with_alpha(col,120 if lit else 30 if state else 10),outline=A.with_alpha(col,255 if lit else 130 if state else 45),width=4 if lit else 2)
        # an arrow into the corner
        sx=-1 if k%2==0 else 1; sy=-1 if k<2 else 1; ax=x+(24 if sx<0 else qw-24); ay=y+(24 if sy<0 else qh-24); a=255 if lit else 170 if state else 60
        c.line([(ax-sx*26,ay-sy*26),(ax,ay)],A.with_alpha(col,a),4); c.line([(ax-sx*16,ay),(ax,ay),(ax,ay-sy*16)],A.with_alpha(col,a),4)
    if state==0:
        c.panel((w/2-112,fh/2-27,224,54),radius=27,fill='f2141219',outline='80f4efe2',width=2); c.text('PADS OFF',w/2,fh/2,24,'d0f4efe2','SemiBold','mm',spacing=3)
    for t,x in(('LEFT-RIGHT',22),('UP-DOWN',262),('PRESS',446)): c.text(t,x,h-26,15,'ffb9b4a4','SemiBold','lm',spacing=1)
    return c.image().convert('RGB')

def matrix_page():
    im=G.background(47); G.ornament(im,[(-10,20),(150,30),(330,8),(500,24)],47,.9); G.edge(im,(820,0,1280,30),20,49); G.titlebar(im,0)
    rows=[((x,y,ROW_W,ROW_H),None,SIDE_A if x<100 else SIDE_B,'a' if x<100 else 'b') for x in ROW_X for y in ROW_Y]; G.panels(im,rows); k=A.Canvas(W,H)
    for x in ROW_X:
        for t,dx,an in(('FROM',12+ICON/2,'ma'),('HOW MUCH  (drag the cable)',ROW_W/2,'ma'),('TO',ROW_W-12-ICON/2,'ma')): k.text(t,x+dx,9,18,CREAM,'SemiBold',an,spacing=1)
        for y in ROW_Y:                                          # an empty socket at each end, and a dotted line for a cable that is not plugged in
            cy=y+10+ICON/2; n=26; x1,x2=x+12+ICON+14,x+ROW_W-12-ICON-14
            for i in range(n): k.dot(x1+(x2-x1)*i/(n-1),cy,1.6,'50f4efe2')
    im.alpha_composite(k.image()); im.save(os.path.join(OUT,'page_cables.png'))
def badge(col,draw,off=False):
    c=A.Canvas(ICON,ICON); s=ICON
    c.panel((3,3,s-6,s-6),radius=20,fill='ff17141c' if off else A.mix('ff100e15',col,.22),outline=A.with_alpha(col,90 if off else 255),width=2.4)
    draw(c,s/2,s/2,A.with_alpha(CREAM,110) if off else 'fffff6e0'); return c.image()
def curve(c,f,col,cx,cy,w=50,h=30,n=60): c.line([(cx-w/2+w*i/n,cy-h/2*f(i/n)) for i in range(n+1)],col,4)
def src_strip():
    env=lambda a,d,s:(lambda t:-1+2*(t/a if t<a else 1-(1-s)*(t-a)/d if t<a+d else s if t<.75 else s*(1-(t-.75)/.25)))
    def plus(c,x,y,q): c.line([(x-12,y),(x+12,y)],q,4); c.line([(x,y-12),(x,y+12)],q,4)
    def bars(c,x,y,q): [c.rect((x-24+i*13,y+16-(i+1)*8,8,(i+1)*8),q) for i in range(4)]
    def keys(c,x,y,q): c.panel((x-25,y-17,50,34),radius=4,outline=q,width=3); [c.line([(x-12.5+i*12.5,y-17),(x-12.5+i*12.5,y+17)],q,2.5) for i in range(3)]; [c.rect((x-16+i*12.5,y-17,7,18),q) for i in range(3)]
    def dice(c,x,y,q): c.panel((x-20,y-20,40,40),radius=9,outline=q,width=3.4); [c.dot(x+a*10,y+b*10,3.8,q) for a,b in((-1,-1),(1,1),(0,0),(1,-1),(-1,1))]
    def alt(c,x,y,q): [(c.line([(x-20*s,y-9*s),(x+20*s,y-9*s)],q,4),c.line([(x+10*s,y-19*s),(x+20*s,y-9*s),(x+10*s,y+1*s)],q,4)) for s in(1,-1)]
    def press(c,x,y,q): c.panel((x-24,y+8,48,12),radius=4,outline=q,width=3); c.line([(x,y-22),(x,y+2)],q,4.5); c.line([(x-10,y-8),(x,y+2),(x+10,y-8)],q,4.5)
    def slide(c,x,y,q): c.line([(x,y-22),(x,y+22)],q,4.5); c.line([(x-10,y-12),(x,y-22),(x+10,y-12)],q,4.5); c.line([(x-10,y+12),(x,y+22),(x+10,y+12)],q,4.5)
    def wheel(c,x,y,q): c.panel((x-11,y-24,22,48),radius=10,outline=q,width=3.4); c.line([(x-7,y-5),(x+7,y-5)],q,5)
    sine=lambda t:math.sin(6.283*t*1.5)*.9; tri=lambda t:(4*abs((t*1.5+.25)%1-.5)-1)*.95
    I=[plus,lambda c,x,y,q:curve(c,sine,q,x,y),lambda c,x,y,q:curve(c,tri,q,x,y),lambda c,x,y,q:curve(c,lambda t:-1+2*math.exp(-t*3.6),q,x,y),
       lambda c,x,y,q:(curve(c,env(.12,.25,.55),q,x,y-6,46,24),c.text('A',x,y+22,19,q,'Bold','mm')),lambda c,x,y,q:(curve(c,env(.12,.25,.55),q,x,y-6,46,24),c.text('B',x,y+22,19,q,'Bold','mm')),
       bars,keys,dice,alt,press,slide,wheel]
    assert len(I)==len(SRC)
    A.film_strip([badge('ff8a8578' if i==0 else SIDE_A,d,i==0) for i,d in enumerate(I)],os.path.join(OUT,'src_icons.png'))
def dst_strip():
    names=[('+',None),('MORPH',None),('COLOR',None),('PITCH',None)]+[(n,s) for n in('PITCH','CUTOFF','RESO','SHAPE','LEVEL','PAN','START') for s in'AB']+[('FX','A'),('FX','B'),('DELAY',None),('REVERB',None),('LFO 1','RATE'),('LFO 1','DEPTH'),('LFO 2','RATE')]
    assert len(names)==25; fr=[]
    for i,(n,s) in enumerate(names):
        col='ff8a8578' if i==0 else SIDE_A if s=='A' else SIDE_B if s=='B' else ACC2
        def d(c,x,y,q,n=n,s=s,i=i):
            if i==0: c.line([(x-12,y),(x+12,y)],q,4); c.line([(x,y-12),(x,y+12)],q,4)
            elif s in('A','B'): c.text(s,x,y-11,34,col,'Bold','mm'); c.text(n,x,y+21,16,q,'Bold','mm')
            elif s: c.text(n,x,y-11,20,q,'Bold','mm'); c.text(s,x,y+14,16,col,'Bold','mm')
            else: c.text(n,x,y,18,q,'Bold','mm')
        fr.append(badge(col,d,i==0))
    A.film_strip(fr,os.path.join(OUT,'dst_icons.png'))
def cable_strip():
    """thicker and brighter with more amount: one colour pushes up, the other pulls down, a thin grey wire does nothing"""
    w,h=CABLE; fr=[]
    for i in range(NCABLE):
        a=(i-(NCABLE-1)/2)/((NCABLE-1)/2); m=abs(a); up=a>=0; col='ff8a8578' if m<.02 else UP if up else DOWN; c=A.Canvas(w,h)
        sag=(1 if up else -1)*-5*m; P=[(10+(w-20)*t/60,h/2+sag*math.sin(math.pi*t/60)) for t in range(61)]
        c.line(P,'ff000000',5+11*m); c.line(P,col,2.5+9*m,glow=0 if m<.02 else 4+3*m); c.line(P,'90ffffff',.8+1.6*m)
        for q in(P[0],P[-1]): c.dot(q[0],q[1],7.5,'ff17141c'); c.dot(q[0],q[1],5,col)
        if m>=.02:
            for t in(20,40): x,y=P[t]; s=5+4*m; d=1 if up else -1; c.polygon([(x-s,y-s*1.0*d+0),(x+s,y-s*1.0*d),(x,y+s*-2.2*d)],fill='fffff6e0')
        fr.append(c.image())
    A.film_strip(fr,os.path.join(OUT,'cable.png'))
if __name__=='__main__':
    pads_page(); A.film_strip([pad_frame(i) for i in range(6)],os.path.join(OUT,'pad_corners.png')); matrix_page(); src_strip(); dst_strip(); cable_strip()
