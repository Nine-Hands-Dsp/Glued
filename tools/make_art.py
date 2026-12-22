# Calques de la facade GLUED (NINE HANDS | DSP), repere 1600 x 2680. Polices Orbitron installees ; pip install cairocffi opencv-python playwright
import numpy as np, cv2, math, cairocffi as C, os
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)));A=ROOT+'/tools/src/';OUT=ROOT+'/assets/'; W,H=1600,2680
MINT=(0,.85,.63); INK=(.91,.92,.94); DIM=(.55,.56,.60)
rng=np.random.default_rng(9)
# fond : alu graphite brosse, lumiere en haut a gauche a 45 deg
n=cv2.GaussianBlur(rng.normal(0,1,(H,W)).astype('f4'),(0,0),sigmaX=70,sigmaY=.6); n/=n.std()
n2=cv2.GaussianBlur(rng.normal(0,1,(H,W)).astype('f4'),(0,0),sigmaX=14,sigmaY=.5); n2/=n2.std()
y,x=np.mgrid[0:H,0:W].astype('f4'); t=(x+y)/(W+H)
g=1.13-.27*t+.05*np.exp(-((t-.30)/.07)**2)
bg=np.clip(np.stack([(b+n*1.5+n2*.9)*g for b in (47,42,41)],-1),0,255).astype('u1')
cv=np.dstack([bg,np.full((H,W),255,'u1')]).copy(order='C')
def shadow(cx,cy,w,h,r,off,blur,a):   # ombre portee a 45 deg
    s=4; m=np.zeros((H//s,W//s),'u1')
    x0,y0,x1,y1=[int(v/s) for v in(cx-w/2+off,cy-h/2+off,cx+w/2+off,cy+h/2+off)]; rr=int(min(r,w/2,h/2)/s)
    cv2.rectangle(m,(x0+rr,y0),(x1-rr,y1),255,-1);cv2.rectangle(m,(x0,y0+rr),(x1,y1-rr),255,-1)
    for p in((x0+rr,y0+rr),(x1-rr,y0+rr),(x0+rr,y1-rr),(x1-rr,y1-rr)): cv2.circle(m,p,rr,255,-1)
    m=cv2.resize(cv2.GaussianBlur(m,(0,0),blur/s),(W,H)).astype('f4')/255*a
    cv[...,:3]=(cv[...,:3]*(1-m[...,None])).astype('u1')
def put(im,x,y):
    x,y=int(round(x)),int(round(y));h,w=im.shape[:2];a=im[...,3:].astype('f4')/255;d=cv[y:y+h,x:x+w,:3]
    d[:]=(im[...,:3]*a+d*(1-a)).round().astype('u1')
def rd(f): return cv2.imread(A+f,-1)
def scl(i,s):
    p=i.astype('f4');p[...,:3]*=p[...,3:]/255;p=cv2.resize(p,(s,s),interpolation=cv2.INTER_AREA);p[...,:3]/=np.maximum(p[...,3:]/255,1e-4);return np.clip(p,0,255).astype('u1')
def rot(i,d):
    s=i.shape[0];p=i.astype('f4');p[...,:3]*=p[...,3:]/255
    p=cv2.warpAffine(p,cv2.getRotationMatrix2D(((s-1)/2,(s-1)/2),-d,1),(s,s),flags=cv2.INTER_CUBIC);p=np.clip(p,0,255);p[...,:3]/=np.maximum(p[...,3:]/255,1e-4);return np.clip(p,0,255).astype('u1')
def mint(i):
    o=i.copy();o[...,0]=(i[...,0]*.63).astype('u1');o[...,1]=np.maximum(i[...,1],(i[...,0]*.85).astype('u1'));o[...,2]=(i[...,2]*.8).astype('u1');return o

def softkey(on,press=0):
    S=4;w,h=162,88;Y,X=np.mgrid[0:h*S,0:w*S].astype('f4')/S;X+=.125-w/2;Y+=.125-h/2
    def sd(hw,hh,r,dx=0,dy=0):
        qx=np.abs(X-dx)-hw+r;qy=np.abs(Y-dy)-hh+r;return np.hypot(np.maximum(qx,0),np.maximum(qy,0))+np.minimum(np.maximum(qx,qy),0)-r
    cov=lambda d:np.clip(.5-d*S/1.5,0,1)
    d=sd(68,31,15);t=np.clip(-d/15,0,1);z=15*(.62 if not press else .30)*np.sin(t*np.pi/2)**1.0      # dome doux de 15 px
    z=cv2.GaussianBlur(z,(0,0),2.2*S);gy,gx=np.gradient(z,1/S);n=1/np.sqrt(gx*gx+gy*gy+1);l=np.array([-.5,-.5,.7071])
    lam=(-gx*l[0]-gy*l[1]+l[2])*n;sh=np.clip(lam/.7071,0,2)
    hx,hy=l[0],l[1];hv=np.array([hx,hy,l[2]+1]);hv/=np.linalg.norm(hv);sp=np.clip((-gx*hv[0]-gy*hv[1]+hv[2])*n,0,1)**26
    base=np.array([49,45,44.]) if not on else np.array([50,50,44.])
    f=base*(.30+.70*sh**1.5)[...,None]+sp[...,None]*np.array([17,16,16.])*np.clip(1-t*.55,0,1)[...,None]
    if on:f+=np.array([24,32,0])*np.exp(-(X/46)**2-(Y/20)**2)[...,None]*.275
    if press:f*=.80
    rgb=np.zeros((h*S,w*S,3));a=np.zeros((h*S,w*S))
    def over(c,m):
        nonlocal rgb,a;na=m+a*(1-m);rgb=(np.asarray(c,float)*m[...,None]+rgb*(a*(1-m))[...,None])/np.maximum(na,1e-5)[...,None];a=na
    over([88,84,82],cov(sd(72,35,18,1.2,1.2))*.55);over([9,8,8],cov(sd(72,35,18)));over(f,cov(d))
    p=np.dstack([rgb*a[...,None],a*255]).astype('f4');p=cv2.resize(p,(w,h),interpolation=cv2.INTER_AREA);p[...,:3]/=np.maximum(p[...,3:]/255,1e-4);return np.clip(p,0,255).astype('u1')
# ------- passe 1 : pieces
K=[];ang=lambda v:-135+270*v
def knob(cx,cy,d,v,name,labels,tick0=0):
    shadow(cx,cy,d,d,d/2,d*.055,d*.06,.75);shadow(cx,cy,d*1.02,d*1.02,d/2,0,d*.03,.5);K.append((cx,cy,d,v,name,labels))
B=380;S=220
lin=lambda *l:[(i/(len(l)-1),s) for i,s in enumerate(l)]
knob(430,1452,B,.45,'THRESHOLD',lin('0','-10','-20','-30','-40'))
knob(330,1990,S,5/6,'ATTACK  ms',lin('.01','.1','.3','1','3','10','30'))
knob(1270,1990,S,1,'RELEASE  s',lin('.1','.2','.4','.6','.8','1.2','AUTO'))
knob(800,1990,S,1,'RANGE  dB',lin('0','-20','-40','-60','FULL'))
knob(800,2400,S,1,'MIX  %',[(0,'0'),(0.3039,'25'),(.5,'50'),(0.6961,'75'),(1,'100')])
knob(1170,1452,B,.15,'MAKEUP',lin('0','+10','+20','+30','+40'))
knob(330,2400,S,.35,'LOW CUT  Hz',lin('OFF','60','200','650','2k'))
knob(1270,2400,S,1,'STEREO LINK',lin('0','25','50','75','100'))
BT=[]
put(rd('Preset_Screen.png'),353,1062)
# ------- passe 2 : vectoriel
sf=C.ImageSurface.create_for_data(cv,C.FORMAT_RGB24,W,H);c=C.Context(sf)
fo=C.FontOptions();fo.set_hint_style(C.HINT_STYLE_NONE);c.set_font_options(fo)
EX=[]
def text(s,x,y,sz,col=INK,bold=False,al=1,sp=0,track=True):
    c.select_font_face('Orbitron Medium' if not bold else 'Orbitron',C.FONT_SLANT_NORMAL,C.FONT_WEIGHT_BOLD if bold else C.FONT_WEIGHT_NORMAL);c.set_font_size(sz)
    w=sum(c.text_extents(q)[4]+sp for q in s)-sp;X=x-w/2 if al==1 else(x if al==0 else x-w);Y=y+sz*.36;c.set_source_rgba(*col)
    if track:EX.append((s,X,y-sz*.4,X+w,y+sz*.4))
    for q in s:c.move_to(X,Y);c.show_text(q);X+=c.text_extents(q)[4]+sp
def P(cx,cy,r,a):a=math.radians(a);return cx+r*math.sin(a),cy-r*math.cos(a)
def line(p,q,w,col):c.set_line_width(w);c.set_line_cap(C.LINE_CAP_ROUND);c.set_source_rgba(*col);c.move_to(*p);c.line_to(*q);c.stroke()
def arc(cx,cy,r,a,b,w,col):c.set_line_width(w);c.set_line_cap(C.LINE_CAP_ROUND);c.set_source_rgba(*col);c.new_path();c.arc(cx,cy,r,math.radians(a-90),math.radians(b-90));c.stroke()
for cx,cy,d,v,name,lab in K:
    big=d>250;r=d/2;gr=r*.805;gw=r*.062
    fr=[q[0] for q in lab];tk=[(q,1) for q in fr]+[((u+v)/2,0) for u,v in zip(fr,fr[1:])]
    for q,M in tk:
        a=ang(q);line(P(cx,cy,r+(16 if big else 11),a),P(cx,cy,r+((42 if big else 24) if M else(30 if big else 18)),a),(5 if big else 3.4) if M else 2.6,INK if M else DIM)
    for f,s in lab:
        X,Y=P(cx,cy,r+(72 if big else 47),ang(f));u=math.sin(math.radians(ang(f)));text(s,X+u*(14 if big else 10),Y,28 if big else 22,al=1)
    text(name,cx,cy+(273 if big else 182),46 if big else 26,bold=big,sp=1)
for s,X,Y in(('RATIO',473,1012),('PEAK',800,1012),('SIDECHAIN',951,1012),('COMP',1127,1012),('SAMPLE',1278,1012)):text(s,X,Y,24)
text('GLUED',95,112,84,bold=True,al=0,sp=8);text('BUS COMPRESSOR',98,178,24,al=0,sp=5)

# ------- ecran : trace de la reduction + barre graduee (dessin propre a GLUED)
x0,y0,w,h=250,285,1100,560
def rr(x,y,w,h,r):c.new_path();c.arc(x+w-r,y+r,r,-math.pi/2,0);c.arc(x+w-r,y+h-r,r,0,math.pi/2);c.arc(x+r,y+h-r,r,math.pi/2,math.pi);c.arc(x+r,y+r,r,math.pi,1.5*math.pi);c.close_path()
for q in range(10,0,-1):rr(x0-q,y0-q,w+2*q,h+2*q,26+q);c.set_source_rgba(0,0,0,.07);c.fill()
rr(x0-2,y0-2,w+6,h+6,26);c.set_source_rgba(1,1,1,.13);c.fill()
rr(x0,y0,w,h,24);gr=C.LinearGradient(x0,y0,x0+w*.6,y0+h);gr.add_color_stop_rgb(0,.030,.034,.038);gr.add_color_stop_rgb(1,.012,.016,.018);c.set_source(gr);c.fill()
sf.flush()
base=c
def layer():
    global c
    a=C.ImageSurface(C.FORMAT_ARGB32,W,H);c=C.Context(a);c.set_font_options(fo);return a
def save(a,name):
    a.flush();p=np.frombuffer(a.get_data(),'u1').reshape(H,W,4)[y0:y0+h,x0:x0+w].astype('f4').copy();return p
def wr(p,name):
    p=p.copy();p[...,:3]/=np.maximum(p[...,3:]/255,1e-4);cv2.imwrite(OUT+name,np.clip(p,0,255).round().astype('u1'))
PX,PY,RA,HA=x0+w/2,y0+150+590,590,48
AN=lambda d:-HA+2*HA*(d/20)   # comme The Glue : 0 dB a gauche, 20 dB a droite, echelle lineaire
LY=layer();c.save();rr(x0+10,y0+10,w-20,h-20,16);c.clip()
gl=C.RadialGradient(PX,y0+h+40,0,PX,y0+h+40,620)
for q,a in((0,.20),(.35,.10),(.7,.025),(1,0)):gl.add_color_stop_rgba(q,0,.62,.47,a)
c.set_source(gl);c.paint()
c.restore();wr(save(LY,0),'VU_Glow.png')
LY=layer();c.save();rr(x0+10,y0+10,w-20,h-20,16);c.clip()
RED=(.93,.22,.20)
c.set_line_cap(C.LINE_CAP_BUTT)
def seg(d0,d1,wd,col):c.set_line_width(wd);c.set_line_cap(C.LINE_CAP_BUTT);c.set_source_rgb(*col);c.new_path();c.arc(PX,PY,RA,math.radians(AN(d0)-90),math.radians(AN(d1)-90));c.stroke()
seg(0,16,4,INK);seg(16,20,10,RED)
for d in(0,4,8,12,16,20):
    col=RED if d>16 else INK;line(P(PX,PY,RA,AN(d)),P(PX,PY,RA+26,AN(d)),4.5,col)
    X,Y=P(PX,PY,RA+56,AN(d));c.save();c.translate(X,Y);c.rotate(math.radians(AN(d)));text(str(d),0,0,32,col,track=False);c.restore()
for d in(1,2,3,5,6,7,9,10,11,13,14,15,17,18,19):line(P(PX,PY,RA,AN(d)),P(PX,PY,RA+15,AN(d)),2.6,RED if d>16 else DIM)
text('GAIN REDUCTION',x0+38,y0+h-46,22,al=0,sp=1);text('dB',x0+w-38,y0+h-46,22,al=2)
c.restore();wr(save(LY,0),'VU_Scale.png')
LY=layer();c.save();rr(x0+10,y0+10,w-20,h-20,16);c.clip()
c.new_path();yb=y0+h-10;c.move_to(PX-248,yb);c.line_to(PX-212,yb-72);c.curve_to(PX-206,yb-82,PX-199,yb-84,PX-190,yb-84);c.line_to(PX+190,yb-84);c.curve_to(PX+199,yb-84,PX+206,yb-82,PX+212,yb-72);c.line_to(PX+248,yb);c.close_path()
g4=C.LinearGradient(0,yb-84,0,yb);g4.add_color_stop_rgb(0,.115,.118,.125);g4.add_color_stop_rgb(1,.055,.057,.062);c.set_source(g4);c.fill_preserve();c.set_line_width(1.6);c.set_source_rgba(1,1,1,.12);c.stroke()
c.restore()
rr(x0+10,y0+10,w-20,h-20,16);c.clip();g3=C.LinearGradient(x0,y0,x0+430,y0+430);g3.add_color_stop_rgba(0,1,1,1,.085);g3.add_color_stop_rgba(1,1,1,1,0);c.set_source(g3);c.paint();c.reset_clip()
ov=save(LY,0)
c=base
from playwright.sync_api import sync_playwright
svg=open(ROOT+'/logo/NineHandsLogoWhite.svg').read()
with sync_playwright() as p:
    b=p.chromium.launch();pg=b.new_page(viewport={'width':360,'height':60});pg.set_content('<style>body{margin:0}svg{width:360px;height:auto;display:block}</style>'+svg[svg.find('<svg'):]);pg.screenshot(path='/tmp/glued_logo.png',omit_background=True);b.close()
lo=cv2.imread('/tmp/glued_logo.png',-1);ys,xs=np.where(lo[...,3]>8);lo=lo[ys.min():ys.max()+1,xs.min():xs.max()+1];
lx,ly=int(round(w/2-lo.shape[1]/2)),int(round(h-50-lo.shape[0]/2));l=lo.astype('f4');al=l[...,3:]/255;d=ov[ly:ly+lo.shape[0],lx:lx+lo.shape[1]];d[...,:3]=l[...,:3]*al+d[...,:3]*(1-al);d[...,3:]=l[...,3:]+d[...,3:]*(1-al)
wr(ov,'VU_Overlay.png')
hl=mint(rd('LED_Halo.png'));hl[...,3]=hl[...,3]//2
def red(i):return i[...,[1,2,0,3]] if 0 else np.dstack([(i[...,2]*.55).astype('u1'),(i[...,1]*.42).astype('u1'),np.maximum(i[...,0],i[...,2]),i[...,3]])
for n_,q in(('LED_Halo',hl),('LED_On',mint(rd('LED_On.png'))),('LED_Off',mint(rd('LED_Off.png'))),('LED_Red',red(rd('LED_On.png'))),('LED_RedHalo',np.dstack([red(rd('LED_Halo.png'))[...,:3],hl[...,3]]))):cv2.imwrite(OUT+n_+'.png',q)
for n_,o,p_ in(('Off',0,0),('On',1,0),('PressOff',0,1),('PressOn',1,1)):cv2.imwrite(OUT+'Key_'+n_+'.png',softkey(o,p_))
sf.mark_dirty()
text('POWER',1290,165,24);text('CLIP',1450,165,24);sf.flush()
cv2.imwrite(OUT+'Panel.png',cv[...,:3])
for i,a in enumerate(EX):
    for b in EX[i+1:]:
        if a[1]<b[3] and b[1]<a[3] and a[2]<b[4] and b[2]<a[4]:print('CHEVAUCHE',a[0],b[0])
    if a[1]<30 or a[3]>W-30:print('BORD',a)

