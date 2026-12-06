# Author: Claude — タイトルロゴ T_TitleLogo.png を描くスクリプト（Pillow）。
# ロゴB案（Bungee・白文字・黒縁・「!!」の点が鉄球）＋右上へ飛ぶ鉄球とギザギザの爆発。
# 実行: python3 Scripts/MakeTitleLogo.py  → Content/UI/T_TitleLogo.png
import math
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
import os
HERE=os.path.dirname(os.path.abspath(__file__))
# Fonts: put Bungee-Regular.ttf (Google Fonts, SIL OFL) in Scripts/Fonts/
F=os.path.join(HERE,"Fonts")+os.sep
OUT=os.path.join(HERE,"..","Content","UI")+os.sep

def steel_gradient(w,h,stops):
    g=Image.new("RGB",(1,h))
    for y in range(h):
        t=y/(h-1)
        for i in range(len(stops)-1):
            t0,c0=stops[i]; t1,c1=stops[i+1]
            if t0<=t<=t1:
                k=(t-t0)/(t1-t0) if t1>t0 else 0
                g.putpixel((0,y),tuple(int(c0[j]+(c1[j]-c0[j])*k) for j in range(3)))
                break
    return g.resize((w,h))

STEEL=[(0,(250,252,255)),(0.45,(170,178,190)),(0.5,(90,98,110)),(0.62,(150,158,170)),(1,(225,230,238))]

def sphere(d):
    # metallic ball with highlight
    S=d
    img=Image.new("RGBA",(S,S),(0,0,0,0))
    px=img.load(); r=S/2
    lx,ly,lz=-0.5,-0.6,0.62
    n=math.sqrt(lx*lx+ly*ly+lz*lz); lx,ly,lz=lx/n,ly/n,lz/n
    for y in range(S):
        for x in range(S):
            dx=(x+0.5-r)/r; dy=(y+0.5-r)/r; q=dx*dx+dy*dy
            if q>1: continue
            dz=math.sqrt(1-q)
            diff=max(0,dx*lx+dy*ly+dz*lz)
            # reflection: horizon band (env map)
            ry=dy*2*dz  # rough reflect
            env=200 if dy<0.05 else 70
            env+=int(40*(1-abs(dy)))
            rz=2*diff*dz-lz
            spec=max(0,(2*diff*dz-lz))**40*255
            v=int(0.35*env+0.45*diff*255+spec)
            v=max(0,min(255,v))
            a=255 if q<0.985 else int(255*(1-q)/0.015)
            px[x,y]=(min(255,v),min(255,v+3),min(255,v+8),a)
    return img

def text_layer(txt,font,size):
    f=ImageFont.truetype(font,size)
    l,t,r,b=f.getbbox(txt)
    m=Image.new("L",(r-l+40,b-t+40),0)
    ImageDraw.Draw(m).text((20-l,20-t),txt,font=f,fill=255)
    return m

def outline(mask,px):
    return mask.filter(ImageFilter.MaxFilter(px*2+1))

def compose(layers,W,H):
    pass

def fill_mask(mask,fill):
    if isinstance(fill,Image.Image): src=fill.resize(mask.size).convert("RGBA")
    else: src=Image.new("RGBA",mask.size,fill)
    o=Image.new("RGBA",mask.size,(0,0,0,0)); o.paste(src,(0,0),mask); return o

def styled(mask,fill,strokes):
    # strokes: list of (px,color) outer->inner
    pad=max([p for p,_ in strokes]+[0])+4
    m=Image.new("L",(mask.width+pad*2,mask.height+pad*2),0); m.paste(mask,(pad,pad))
    out=Image.new("RGBA",m.size,(0,0,0,0))
    for p,c in strokes:
        out.alpha_composite(fill_mask(outline(m,p),c))
    out.alpha_composite(fill_mask(m,fill))
    return out

def crop_save(img,name,pad=24):
    bb=img.getbbox(); img=img.crop((bb[0]-pad,bb[1]-pad,bb[2]+pad,bb[3]+pad))
    img.save(OUT+name); print(name,img.size)



def smoothstep(a,b,x):
    t=max(0,min(1,(x-a)/(b-a))); return t*t*(3-2*t)

def sphere(d):
    # smooth metallic shading: soft sky->ground gradient + diffuse + specular, no hard horizon
    S=d*2  # supersample
    img=Image.new("RGBA",(S,S),(0,0,0,0)); px=img.load(); r=S/2
    L=(-0.45,-0.65,0.62); n=math.sqrt(sum(v*v for v in L)); L=tuple(v/n for v in L)
    for y in range(S):
        for x in range(S):
            dx=(x+0.5-r)/r; dy=(y+0.5-r)/r; q=dx*dx+dy*dy
            if q>1: continue
            dz=math.sqrt(1-q)
            nd=dx*L[0]+dy*L[1]+dz*L[2]
            diff=max(0,nd)
            # reflection vector y-component for environment gradient
            ry=2*dz*dy  # approx
            env=0.85-0.6*smoothstep(-0.6,0.9,dy)       # top bright -> bottom dark, smooth
            env+=0.12*smoothstep(0.75,1.0,dy)            # faint bounce light at bottom rim
            Rz=2*nd*dz-L[2]
            spec=max(0,Rz)**60*1.0 + max(0,Rz)**8*0.15
            v=0.18+0.45*env+0.35*diff+spec
            fres=(1-dz)**3*0.25
            v=v*(1-fres)+0.55*fres
            c=max(0,min(255,int(v*235)))
            a=255 if q<0.97 else int(255*max(0,1-q)/0.03)
            px[x,y]=(c,min(255,c+4),min(255,c+10),a)
    return img.resize((d,d),Image.LANCZOS)

def text_block():
    W,H=2000,1100; c=Image.new("RGBA",(W,H),(0,0,0,0))
    l1=text_layer("STEEL BALL",F+"Bungee-Regular.ttf",190)
    l2=text_layer("BANG",F+"Bungee-Regular.ttf",340)
    s1=styled(l1,(255,255,255,255),[(16,(0,0,0,255))])
    s2=styled(l2,(255,255,255,255),[(20,(0,0,0,255))])
    y=40
    c.alpha_composite(s1,((W-s1.width)//2,y)); y+=s1.height-30
    x2=(W-s2.width-220)//2
    c.alpha_composite(s2,(x2,y))
    bx=x2+s2.width+10; top=y+40; h=s2.height-80
    d=ImageDraw.Draw(c)
    for k in range(2):
        x=bx+k*110
        d.rounded_rectangle((x-20,top-20,x+70,top+h*0.62+20),radius=30,fill=(0,0,0,255))
        d.rounded_rectangle((x,top,x+50,top+h*0.62),radius=20,fill=(255,255,255,255))
        bd=96; by=int(top+h*0.70)
        d.ellipse((x+25-bd//2-18,by-18,x+25+bd//2+18,by+bd+18),fill=(0,0,0,255))
        c.alpha_composite(sphere(bd),(x+25-bd//2,by))
    return c.crop(c.getbbox())

JIT=1.0
TIP_ROUND=2  # spike corner roundness (px along each edge)
BURST_DX=0  # extra burst x offset (px)
EFF=0.0  # burst-only shift toward up-right, in steps of ~35px
def burst(c,cx,cy,rx,ry,N=13,seed=2.3,rot=0.15,stroke=11):
    # JIT: 1 = original variation, 0 = all spikes the same length (round outline)
    r0=math.sqrt(rx*ry); rx=rx*JIT+r0*(1-JIT); ry=ry*JIT+r0*(1-JIT)
    pts=[]
    for i in range(N*2):
        a=rot+math.pi*2*i/(N*2)
        k=(1.0 if i%2==0 else 0.62)*(1+0.14*JIT*math.sin(i*seed))
        pts.append((cx+rx*k*math.cos(a),cy+ry*k*math.sin(a)))
    # round every corner: replace each vertex with a quadratic curve that starts/ends
    # TIP_ROUND px along the two edges (capped at 45% of the edge length)
    rp=[]
    n=len(pts)
    for i in range(n):
        p0,p1,p2=pts[i-1],pts[i],pts[(i+1)%n]
        def toward(a,b):
            L=math.hypot(b[0]-a[0],b[1]-a[1]); t=min(TIP_ROUND,0.45*L)/L if L else 0
            return (a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t)
        q0,q2=toward(p1,p0),toward(p1,p2)
        for k in range(11):
            u=k/10
            rp.append(((1-u)**2*q0[0]+2*(1-u)*u*p1[0]+u*u*q2[0],
                       (1-u)**2*q0[1]+2*(1-u)*u*p1[1]+u*u*q2[1]))
    # draw at 4x for clean anti-aliased edges, outline = round-jointed thick line
    SS=4
    xs=[p[0] for p in rp]; ys=[p[1] for p in rp]
    x0=int(min(xs))-stroke-4; y0=int(min(ys))-stroke-4
    w=int(max(xs))-x0+stroke+5; h=int(max(ys))-y0+stroke+5
    big=[((x-x0)*SS,(y-y0)*SS) for x,y in rp]
    lay=Image.new("RGBA",(w*SS,h*SS),(0,0,0,0)); d=ImageDraw.Draw(lay)
    d.polygon(big,fill=(0,0,0,255))
    d.line(big+[big[0]],fill=(0,0,0,255),width=stroke*2*SS,joint="curve")
    r=stroke*SS
    for x,y in big[::3]: d.ellipse((x-r,y-r,x+r,y+r),fill=(0,0,0,255))
    d.polygon(big,fill=(255,255,255,255))
    lay=lay.resize((w,h),Image.LANCZOS)
    c.alpha_composite(lay,(x0,y0))

def lines_geom(bx,by,br,s,offs):
    ux,uy=math.cos(math.radians(-40)),math.sin(math.radians(-40)); px,py=-uy,ux
    out=[]
    for off,length in offs:
        length*=s
        sx=bx+px*off*br*1.1-ux*br*0.75; sy=by+py*off*br*1.1-uy*br*0.75
        pts=[]
        for i in range(21):
            t=i/20; Ld=t*length; bend=t*t*20*s*(1 if off>0 else -1)
            pts.append((sx-ux*Ld+px*bend, sy-uy*Ld+py*bend))
        out.append(pts)
    return out

OFFS4=[(-0.7,190),(-0.23,270),(0.23,250),(0.68,170)]

def speed_lines(c,bx,by,br,s,variant):
    if variant=="0_current":   # previous look, scaled
        geo=lines_geom(bx,by,br,s,OFFS4); m=Image.new("L",c.size,0); d=ImageDraw.Draw(m)
        for p in geo: d.line(p,fill=255,width=int(12*s),joint="curve")
        c.alpha_composite(fill_mask(outline(m,4),(255,255,255,255))); c.alpha_composite(fill_mask(m,(0,0,0,255))); return
    if variant=="1_thin":
        geo=lines_geom(bx,by,br,s,OFFS4); m=Image.new("L",c.size,0); d=ImageDraw.Draw(m)
        for p in geo: d.line(p,fill=255,width=4,joint="curve")
        c.alpha_composite(fill_mask(m,(0,0,0,255))); return
    if variant=="2_translucent":
        geo=lines_geom(bx,by,br,s,OFFS4); m=Image.new("L",c.size,0); d=ImageDraw.Draw(m)
        for p in geo: d.line(p,fill=255,width=int(10*s),joint="curve")
        c.alpha_composite(fill_mask(m,(0,0,0,90))); return
    if variant=="3_gray":
        geo=lines_geom(bx,by,br,s,OFFS4); m=Image.new("L",c.size,0); d=ImageDraw.Draw(m)
        for p in geo: d.line(p,fill=255,width=int(8*s),joint="curve")
        c.alpha_composite(fill_mask(m,(165,170,180,255))); return
    if variant=="4_taper_fade":  # thick near ball, thin & fading toward tail
        geo=lines_geom(bx,by,br,s,OFFS4)
        for p in geo:
            layer=Image.new("RGBA",c.size,(0,0,0,0)); d=ImageDraw.Draw(layer)
            for i in range(len(p)-1):
                t=i/(len(p)-1); w=max(1,int((9*s)*(1-t)+1)); a=int(230*(1-t))
                d.line((p[i],p[i+1]),fill=(0,0,0,a),width=w)
            c.alpha_composite(layer)
        return
    if variant=="5_few_short":  # only 2 short lines
        geo=lines_geom(bx,by,br,s,[(-0.35,170),(0.35,140)]); m=Image.new("L",c.size,0); d=ImageDraw.Draw(m)
        for p in geo: d.line(p,fill=255,width=int(8*s),joint="curve")
        c.alpha_composite(fill_mask(m,(0,0,0,255))); return
    if variant=="6_dashed":
        geo=lines_geom(bx,by,br,s,OFFS4); m=Image.new("L",c.size,0); d=ImageDraw.Draw(m)
        for p in geo:
            for i in range(0,len(p)-1,3): d.line((p[i],p[min(i+2,len(p)-1)]),fill=255,width=int(7*s))
        c.alpha_composite(fill_mask(m,(0,0,0,255))); return
    if variant=="7_none": return

def build(variant,shift=0.0,tag=None):
    T=text_block(); s=0.7
    W,H=T.width+800,T.height+650
    c=Image.new("RGBA",(W,H),(0,0,0,0))
    tx,ty=60,500
    br=int(135*s)
    # anchor the ball group at the same spot relative to the text's top-right corner, pulled in a bit
    bx,by=tx+T.width+int(110*s)+10, ty-int(150*s)
    # move toward logo centre: left and down
    bx-=int(shift*330); by+=int(shift*170)
    burst(c,bx-int(30*s)+int(EFF*35)+BURST_DX,by+int(30*s)-int(EFF*28),int(470*s),int(360*s),stroke=11)
    speed_lines(c,bx,by,br,s,variant)
    ring_w=int(18*s)+2
    ring=Image.new("RGBA",(br*2+ring_w*2,br*2+ring_w*2),(0,0,0,0))
    ImageDraw.Draw(ring).ellipse((0,0,ring.width-1,ring.height-1),fill=(0,0,0,255))
    ring.alpha_composite(sphere(br*2),(ring_w,ring_w))
    c.alpha_composite(ring,(bx-br-ring_w,by-br-ring_w))
    c.alpha_composite(T,(tx,ty))
    crop_save(c,"T_TitleLogo.png")
    return c






JIT=0.75; EFF=1
BURST_DX=-(int(18*0.7)+2)   # ball outline width (14px)
c=build("4_taper_fade",0.25,"final")

# 文字（STEEL BALL BANG !!）の中心がロゴ画像の中心に来るように、左に透明な余白を足す（12/6）。
# 文字は x=24〜1275、画像の幅は 1632 なので、2*(1632/2 - (24+1275)/2) = 333px
LEFT_PAD = 294   # 333（文字が中央）から 39px 減らした = 画面で約30px 左にずらす（12/6 ユーザー指示）
_img = Image.open(OUT + "T_TitleLogo.png").convert("RGBA")
_out = Image.new("RGBA", (_img.width + LEFT_PAD, _img.height), (0, 0, 0, 0))
_out.alpha_composite(_img, (LEFT_PAD, 0))
_out.save(OUT + "T_TitleLogo.png")
