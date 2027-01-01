#!/usr/bin/env python3
"""Turns the guitarist of the tuner screen into firmware_gd32/src/tun_girl_art.h.

Based on "Kuudere Visual Novel Sprite" by LisadiKaprio, https://opengameart.org/content/kuudere-visual-novel-sprite,
licensed CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/). Changed here: glasses and book taken off, hair and
uniform recoloured, hair clips, guitar, strap, one sleeve and three expressions added, scaled down to pedal pixels.

    python tools/make_tuner_girl.py "kuudere LisadiKaprio.psd" [preview.png]        (the PSD is in the archive on that page)
"""
import math, os, struct, sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter
NCOL = 96; SC = .36; OX, OY = 104, 85; FW, FH = 150, 188          # colours; source -> pedal pixels; frame that all layers share
# --- layered Photoshop file
def unrle(d,h,rows,w):
    out=bytearray(); p=0
    for n in rows:
        e=p+n; r=bytearray()
        while p<e:
            c=d[p]; p+=1
            if c<128: r+=d[p:p+c+1]; p+=c+1
            elif c>128: r+=bytes([d[p]])*(257-c); p+=1
        out+=r[:w].ljust(w,b'\0')
    return bytes(out)
def load(path):
    d=open(path,'rb').read(); u=lambda f,o: struct.unpack_from('>'+f,d,o)[0]
    ch,H,W,dep,mode=struct.unpack_from('>HIIHH',d,12); o=26; o+=4+u('I',o); o+=4+u('I',o)
    o+=4; ln=u('I',o); o+=4; n=abs(u('h',o)); o+=2; L=[]
    for _ in range(n):
        t,l,b,r,nc=struct.unpack_from('>iiiiH',d,o); o+=18; cs=[]
        for _ in range(nc): cs.append((u('h',o),u('I',o+2))); o+=6
        bm=d[o+4:o+8].decode(); op,cl,fl=d[o+8],d[o+9],d[o+10]; ex=u('I',o+12); o+=16; e=o+ex
        q=o; q+=4+u('I',q); q+=4+u('I',q); nl=d[q]; name=d[q+1:q+1+nl].decode('mac_roman'); q+=(nl+4)//4*4; sec=0
        while q<e-8:
            k=d[q+4:q+8].decode('latin1'); s=u('I',q+8)
            if k=='lsct': sec=u('I',q+12)
            if k=='luni': c=u('I',q+12); name=d[q+16:q+16+2*c].decode('utf-16be').rstrip('\0')
            q+=12+s+(s&1)
        o=e; L.append(dict(name=name,box=(l,t,r,b),cs=cs,bm=bm,op=op,clip=cl,vis=not fl&2,sec=sec))
    for y in L:
        l,t,r,b=y['box']; w,h=r-l,b-t; c={}
        for i,s in y['cs']:
            z=u('H',o)
            if w and h and i>=-1:
                if z==0: c[i]=d[o+2:o+2+w*h]
                elif z==1: rows=struct.unpack_from(f'>{h}H',d,o+2); c[i]=unrle(d[o+2+2*h:o+s],h,rows,w)
            o+=s
        im=Image.new('RGBA',(W,H))
        if c and 0 in c:
            f=lambda i: Image.frombytes('L',(w,h),c[i]) if i in c else Image.new('L',(w,h),255)
            im.paste(Image.merge('RGBA',(f(0),f(1),f(2),f(-1))),(l,t))
        y['im']=im
    st=[]; path=[]           # groups are listed bottom to top: section divider first
    for y in reversed(L):
        if y['sec'] in(1,2): path.append(y['name'])
        elif y['sec']==3: path.pop()
        y['path']='/'.join(path)
    return W,H,L
def blend(dst,ly):                    # one layer group: base with its clipped layers, then over dst
    out=None
    for i in ly:
        y=L[i]; im=y['im']; a=im.getchannel('A').point(lambda v,o=y['op']: v*o//255)
        if y['clip']:
            rgb=im.convert('RGB'); b=out.convert('RGB'); m=ImageChops.multiply(b,rgb) if y['bm']=='mul ' else rgb
            r=Image.composite(m,b,a); r.putalpha(out.getchannel('A')); out=r
        else:
            if out is not None: dst.alpha_composite(out)
            if y['bm']=='mul ': m=ImageChops.multiply(dst.convert('RGB'),im.convert('RGB')); r=Image.composite(m,dst.convert('RGB'),a); r.putalpha(dst.getchannel('A')); dst.paste(r); out=None
            else: out=im.copy(); out.putalpha(a)
    if out is not None: dst.alpha_composite(out)
    return dst
Z=4; LINE=(52,34,38)
def lum(p): return (p[0]*3+p[1]*6+p[2])/2550
def grad(v,st):
    for (a,c),(b,d) in zip(st,st[1:]):
        if v<=b: t=max(0,(v-a)/(b-a)); return tuple(round(x+(y-x)*t) for x,y in zip(c,d))
    return st[-1][1]
def remap(im,f):
    o=im.copy(); q=o.load(); memo={}
    for y in range(im.height):
        for x in range(im.width):
            p=q[x,y]
            if p[3]:
                k=p[:3]
                if k not in memo: memo[k]=f(k)
                q[x,y]=memo[k]+(p[3],)
    return o
HAIR=[(.20,(74,40,32)),(.30,(104,58,40)),(.42,(150,92,56)),(.55,(196,134,84)),(.75,(236,190,136))]
def cloth(p):
    w=min(1,max(0,(p[2]-(p[0]+p[1])/2)/40)); l=lum(p)
    n=grad(l,[(.2,(24,30,60)),(.5,(48,66,128)),(.68,(66,92,168)),(.85,(120,150,215))]); return tuple(round(a+(b-a)*w) for a,b in zip(p,n))
line=lambda p: LINE if lum(p)<.45 else p
def lay(ids,f=None): 
    r=blend(Image.new('RGBA',(W,H)),ids); return remap(r,f) if f else r
def poly(pts,fill,wd=0,col=LINE,closed=True):   # smooth-ish brush shape on a 4x canvas
    im=Image.new('RGBA',(W*Z//2,H*Z//2)); d=ImageDraw.Draw(im); k=Z/2; P=[(x*k,y*k) for x,y in pts]
    if fill: d.polygon(P,fill=fill)
    if wd:
        Q=P+[P[0]] if closed else P; d.line(Q,fill=col,width=round(wd*k),joint='curve')
        for x,y in Q: r=wd*k/2; d.ellipse([x-r,y-r,x+r,y+r],fill=col)
    return im.resize((W,H),Image.LANCZOS)
def spl(p,closed=True,n=8):
    m=len(p); o=[]
    for i in range(m if closed else m-1):
        g=lambda j: p[j%m] if closed else p[max(0,min(m-1,j))]
        a,b,c,e=g(i-1),g(i),g(i+1),g(i+2)
        for s in range(n):
            t=s/n; o.append(tuple(.5*(2*b[k]+(c[k]-a[k])*t+(2*a[k]-5*b[k]+4*c[k]-e[k])*t*t+(3*b[k]-a[k]-3*c[k]+e[k])*t**3) for k in(0,1)))
    if not closed: o.append(p[-1])
    return o
def mask(pts): m=Image.new('L',(W,H)); ImageDraw.Draw(m).polygon(pts,fill=255); return m
def cut(im,m): r=im.copy(); r.putalpha(ImageChops.multiply(im.getchannel('A'),m)); return r
# --- body with the guitar in her hands
def guitar(o):
    ca,sa=math.cos(math.radians(-16)),math.sin(math.radians(-16)); ox,oy=258,508
    R=lambda pts: [(ox+x*ca-y*sa,oy+x*sa+y*ca) for x,y in pts]
    A=o.alpha_composite
    A(poly(R([(60,-7),(194,-6),(194,7),(60,8)]),(214,160,100,255),5)); 
    for i in range(9): x=80+i*15; A(poly(R([(x,-5),(x,6)]),None,1.6,(130,84,52),False))
    A(poly(spl(R([(190,-9),(204,-18),(238,-17),(244,-6),(232,8),(204,14),(192,9)])),(74,44,38,255),5))
    for x in(206,219,232): A(poly(R([(x,-24),(x+1,-24)]),None,8,LINE,False)); A(poly(R([(x,-24),(x+1,-24)]),None,4,(222,222,230),False))
    b=spl(R([(-84,4),(-76,-40),(-38,-54),(-4,-41),(24,-46),(54,-56),(70,-42),(56,-22),(54,2),(66,22),(62,44),(34,52),(4,44),(-34,56),(-72,44)]))
    A(poly(b,(172,44,36,255),6)); c=[(sum(p[0] for p in b)/len(b),sum(p[1] for p in b)/len(b))][0]
    for s,col in((.86,(226,92,40,255)),(.68,(246,150,52,255)),(.44,(255,204,98,255))): A(poly([(c[0]+(x-c[0])*s,c[1]+(y-c[1])*s) for x,y in b],col))
    A(poly(b,None,6)); A(poly(spl(R([(14,14),(40,12),(52,30),(36,42),(8,32)])),(250,244,230,255),3))
    for x in(-34,2): A(poly(R([(x,-15),(x+13,-15),(x+13,15),(x,15)]),(60,54,62,255),3)); 
    A(poly(R([(-58,-13),(-50,-13),(-50,13),(-58,13)]),(214,216,226,255),3))
    for y in(-4,0,4): A(poly(R([(-54,y),(192,y*.7)]),None,1.3,(250,240,220),False))
def body():
    skin=lay([1,3,4,5],line); u=remap(blend(Image.new('RGBA',(W,H)),[15,16,17,18]),cloth); u.alpha_composite(remap(L[19]['im'],line)); dressed=skin.copy(); dressed.alpha_composite(u)
    a=poly([(238,300),(288,300),(288,350),(238,350)],(253,214,178,255)); a.alpha_composite(dressed); A=a.alpha_composite; NB,NL=(66,92,168,255),(196,208,240)
    A(poly([(262,440),(318,392),(340,402),(352,440),(346,512),(262,512)],(250,250,252,255)))                     # chest, collar and sleeve that the book used to hide
    A(poly(spl([(291,362),(310,376),(326,394),(322,424),(300,446),(268,462),(286,432),(294,400)]),NB,6)); A(poly(spl([(314,392),(312,418),(294,436),(280,444)],False),None,3,NL,False))
    A(poly([(252,452),(274,448),(288,458),(280,474),(258,470)],(236,84,64,255),5))
    A(poly(spl([(324,396),(342,404),(356,428),(368,470),(374,500),(338,508),(332,470),(326,430)]),(250,250,252,255))); A(poly(spl([(312,378),(328,392),(346,406),(358,430),(369,470),(374,500)],False),None,6,LINE,False)); A(poly(spl([(327,440),(333,474),(338,506)],False),None,5,LINE,False))
    A(poly([(333,478),(370,470),(375,502),(339,510)],NB,6)); A(poly([(338,498),(371,491)],None,3,NL,False))
    s=spl([(192,390),(234,424),(300,474),(350,508)],False); A(poly(s,None,14,LINE,False)); A(poly(s,None,8,(150,92,56),False))
    guitar(a); A(cut(skin,mask([(374,424),(432,424),(432,500),(376,500)])))
    am=mask([(158,566),(170,556),(206,520),(234,474),(246,456),(268,430),(290,424),(326,436),(326,460),(320,506),(300,514),(276,510),(256,512),(244,530),(222,582),(204,604),(172,604)])
    q=cut(dressed,am); p=q.load(); see=set(); st=[(230,520),(290,440),(200,570),(290,470),(300,500)]                  # arm = skin connected to these points, plus its outline
    while st:
        x,y=st.pop()
        if (x,y) in see or p[x,y][3]<128: continue
        c=p[x,y]
        if c[0]-c[2]<16 or c[0]<150: continue
        see.add((x,y)); st+=[(x+1,y),(x-1,y),(x,y+1),(x,y-1)]
    m=Image.new('L',(W,H)); k=m.load()
    for x,y in see: k[x,y]=255
    m=m.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.MinFilter(11)).filter(ImageFilter.GaussianBlur(2)).point(lambda v:255 if v>127 else 0)
    o=Image.new('RGBA',(W,H),LINE+(0,)); o.putalpha(m.filter(ImageFilter.MaxFilter(13)).filter(ImageFilter.GaussianBlur(1))); o.alpha_composite(cut(q,m)); return a,o
# --- head
def head():
    skin=lay([59]); hair=remap(blend(Image.new('RGBA',(W,H)),[60,61]),lambda p: grad(lum(p),HAIR)); ln=remap(L[62]['im'],line)
    sh=poly(spl([(176,166),(196,140),(230,126),(262,122),(300,126),(328,142),(340,160),(326,152),(312,160),(300,146),(284,156),(268,142),(252,154),(236,146),(222,160),(206,152),(192,166)]),(214,158,108,255)).filter(ImageFilter.GaussianBlur(1.2)); hair.paste(Image.blend(hair,Image.composite(sh,hair,sh.getchannel('A')),.8),(0,0),hair.getchannel('A'))
    h=skin.copy(); h.alpha_composite(hair); h.alpha_composite(ln)
    for dx,dy in((0,0),(5,17)):
        p=spl([(316+dx,186+dy),(332+dx,181+dy),(348+dx,172+dy)],False); h.alpha_composite(poly(p,None,15,LINE,False)); h.alpha_composite(poly(p,None,9,(250,200,52),False)); h.alpha_composite(poly([(q[0]-1,q[1]-1.5) for q in p[3:-4]],None,3,(255,242,170),False))
    return h,skin
EY=((228,268),(312,268))
def face(m):
    f=Image.new('RGBA',(W,H)); A=f.alpha_composite; mo=(272,312)
    if m!=1:
        r=Image.new('RGBA',(W,H),(255,150,130,0)); r.putalpha(L[66]['im'].getchannel('A').point(lambda v:v*(200 if m==2 else 130)//255)); A(cut(r,FACE))
    br=L[64]['im'].crop((215,210,330,236))
    if m==0:
        for x,y in EY: A(poly(spl([(x-17,y+1),(x-8,y+9),(x+6,y+10),(x+17,y+2)],False),None,6,LINE,False))
        A(poly(spl([(mo[0]-6,mo[1]),(mo[0],mo[1]-6),(mo[0]+6,mo[1]),(mo[0],mo[1]+7)]),(190,70,70,255),4))
    if m==1:
        for x,y in EY:
            A(poly(spl([(x-11,y),(x-8,y-17),(x+8,y-17),(x+11,y),(x+8,y+16),(x-8,y+16)]),LINE+(255,))); A(poly(spl([(x-7,y+4),(x,y),(x+7,y+4),(x,y+14)]),(150,92,56,255))); A(poly(spl([(x-7,y-9),(x-2,y-14),(x+3,y-8),(x-2,y-3)]),(255,255,255,255)))
        for s,(x,y) in zip((-1,1),EY): A(poly(spl([(x+s*17,y-23),(x+s*2,y-30),(x-s*12,y-37)],False),None,6,LINE,False))
        A(poly(spl([(mo[0]-12,mo[1]+3),(mo[0]-5,mo[1]-4),(mo[0]+2,mo[1]+2),(mo[0]+11,mo[1]-3)],False),None,5,LINE,False))
        A(poly(spl([(334,278),(341,294),(337,305),(329,305),(325,294)]),(150,214,250,255),4,(60,110,170)))
    if m==2:
        for x,y in EY: A(poly(spl([(x-18,y+7),(x-9,y-7),(x+1,y-10),(x+10,y-6),(x+18,y+7)],False),None,7,LINE,False))
        A(poly(spl([(mo[0]-20,mo[1]-14),(mo[0],mo[1]-10),(mo[0]+20,mo[1]-14),(mo[0]+13,mo[1]+7),(mo[0],mo[1]+13),(mo[0]-13,mo[1]+7)]),(176,50,58,255),5)); A(poly(spl([(mo[0]-8,mo[1]+6),(mo[0],mo[1]+1),(mo[0]+8,mo[1]+6),(mo[0],mo[1]+10)]),(244,130,130,255)))
    return f

# --- cut into the layers that move separately, all in one frame of FW x FH
def small(im,lim=None):
    if lim: im=cut(im,mask(lim))
    return im.transform((round(FW/SC),round(FH/SC)),Image.AFFINE,(1,0,OX,0,1,OY)).resize((FW,FH),Image.LANCZOS)
def main():
    global W,H,L,FACE
    W,H,L=load(sys.argv[1]); b,arm=body(); h,skin=head(); FACE=mask([(188,200),(349,200),(349,322),(330,336),(268,342),(206,336),(188,322)])
    lb=[(100,196),(190,196),(190,330),(196,365),(100,365)]; rb=[(345,196),(420,196),(420,365),(338,365),(345,330)]; sides=ImageChops.lighter(mask(lb),mask(rb))
    under=skin.copy(); under.alpha_composite(cut(h,ImageChops.invert(sides)))
    back=poly(spl([(152,190),(260,150),(372,190),(384,300),(374,350),(320,346),(260,350),(200,346),(146,350),(138,300)]),(92,50,36,255),6)
    A={'back':small(back),'body':small(b)}
    for i,w in enumerate((-5,0,6)): A['arm%d'%i]=small(arm.rotate(w,Image.BICUBIC,center=(186,580)))
    A['head']=small(under)
    for i,n in enumerate(('sleep','worry','happy')): A[n]=small(face(i))
    A['left']=small(h,lb); A['right']=small(h,rb)
    box={}; px=[]
    for n,im in A.items():
        im.putalpha(im.getchannel('A').point(lambda v:255 if v>=(70 if n in('sleep','worry','happy') else 128) else 0)); box[n]=im.getbbox()
    base=Image.new('RGBA',(FW,FH)); base.alpha_composite(A['head'])                                              # soft blush: mix it with the skin below, the pedal has no transparency
    for i,n in enumerate(('sleep','worry','happy')):
        f=small(face(i)); q=base.copy(); q.alpha_composite(f); p,z,o=q.load(),base.load(),Image.new('RGBA',(FW,FH)); w=o.load()
        for y in range(FH):
            for x in range(FW):
                if p[x,y][3]>=128 and max(abs(p[x,y][k]-z[x,y][k]) for k in range(3))>5: w[x,y]=p[x,y][:3]+(255,)
        A[n]=o; box[n]=o.getbbox()
    art={n:im.crop(box[n]) for n,im in A.items()}; dat={n:[im.getpixel((x,y)) for y in range(im.height) for x in range(im.width)] for n,im in art.items()}
    px=[p[:3] for d in dat.values() for p in d if p[3]>=128]; s=Image.new('RGB',(len(px),1)); s.putdata(px); s=s.quantize(NCOL,method=Image.MEDIANCUT,kmeans=3,dither=Image.Dither.NONE)
    pal=s.getpalette()[:3*NCOL]; rgb=[tuple(pal[i:i+3]) for i in range(0,len(pal),3)]; idx=iter(s.tobytes()); prev={}; total=0
    out='/* Generated by tools/make_tuner_girl.py: do not edit. One byte per pixel, 0 = see-through.\n * Based on "Kuudere Visual Novel Sprite" by LisadiKaprio (opengameart.org), CC BY 4.0, changed. */\n#pragma once\ntypedef struct { const uint8_t *p; uint8_t x, y, w, h; } TgLayer;                      /* pixels, place in her frame, size */\n'
    out+='static const uint16_t tg_pal[%d] = {0,'%(len(rgb)+1)+','.join('RGB(0x%02X%02X%02Xu)'%c for c in rgb)+'};\n'
    for n,im in art.items():
        d=[1+next(idx) if p[3]>=128 else 0 for p in dat[n]]; prev[n]=d; total+=len(d); x,y=box[n][:2]
        out+='static const uint8_t tg_%s_px[%d] = {\n'%(n,len(d))+''.join('    '+','.join(map(str,d[i:i+50]))+',\n' for i in range(0,len(d),50))+'};\nstatic const TgLayer tg_%s = {tg_%s_px, %d, %d, %d, %d};\n'%(n,n,x,y,im.width,im.height)
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','firmware_gd32','src','tun_girl_art.h'),'w',encoding='utf-8',newline='\n').write(out); print(total,'bytes',{n:box[n] for n in box})
    if len(sys.argv)>2:
        o=Image.new('RGB',(3*160,190),(8,12,16))
        for k,f in enumerate(('sleep','worry','happy')):
            for n in('back','body','arm%d'%k,'head',f,'left','right'):
                x,y=box[n][:2]; w=art[n].width
                for i,c in enumerate(prev[n]):
                    if c: o.putpixel((k*160+x+i%w,y+i//w),rgb[c-1])
        o.resize((o.width*3,o.height*3),0).save(sys.argv[2])
if __name__=='__main__': main()
