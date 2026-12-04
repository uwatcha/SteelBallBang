# Author: Claude
# 操作説明パネル（起動時に出す画像）の SVG を作る。出力: controls_panel.svg（1920x1080、黒背景・白線）
# 文字は丸ゴシックの Nunito ExtraBold（OFL）。線はすべて同じ太さ・丸い端と角。手は一筆書きの輪郭＋指の境目の線
import math
W,H=1920,1080
SW=11
o=[]
def a(s): o.append(s)
FILL=f'fill="#000" stroke="#fff" stroke-width="{SW}" stroke-linejoin="round" stroke-linecap="round"'
LINE=f'fill="none" stroke="#fff" stroke-width="{SW}" stroke-linejoin="round" stroke-linecap="round"'
def f(v): return f'{v:.1f}'
def P(*pts): return ' '.join(f'{f(x)},{f(y)}' for x,y in pts)

def round_poly(pts, r):
    """角を半径 r で丸めた多角形のパス"""
    n=len(pts); d=''
    for i in range(n):
        p0=pts[i-1]; p1=pts[i]; p2=pts[(i+1)%n]
        def toward(p,q,dist):
            dx,dy=q[0]-p[0],q[1]-p[1]; L=math.hypot(dx,dy); t=min(dist/L,0.5)
            return (p[0]+dx*t,p[1]+dy*t)
        A=toward(p1,p0,r); B=toward(p1,p2,r)
        d+=(f'M {f(A[0])} {f(A[1])} ' if i==0 else f'L {f(A[0])} {f(A[1])} ')+f'Q {f(p1[0])} {f(p1[1])} {f(B[0])} {f(B[1])} '
    return d+'Z'

a(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">')
a(f'<rect width="{W}" height="{H}" fill="#000"/>')
FONT='font-family="Nunito, \'M PLUS Rounded 1c\', sans-serif" font-weight="800"'
a(f'<text x="960" y="215" text-anchor="middle" {FONT} font-size="130" fill="#fff" letter-spacing="2">Use Mouse</text>')
a(f'<text x="960" y="660" text-anchor="middle" {FONT} font-size="100" fill="#fff">or</text>')

# ================= 左: マウスを握る手（真上から） =================
cx=520
# マウス本体（手の後ろ）
a(f'<path d="M {cx} 330 C {cx+140} 330 {cx+145} 450 {cx+145} 560 C {cx+145} 710 {cx+105} 790 {cx} 790 C {cx-105} 790 {cx-145} 710 {cx-145} 560 C {cx-145} 450 {cx-140} 330 {cx} 330 Z" {FILL}/>')
a(f'<line x1="{cx}" y1="336" x2="{cx}" y2="378" {LINE}/>')
a(f'<rect x="{cx-14}" y="384" width="28" height="52" rx="14" {FILL}/>')
a(f'<line x1="{cx}" y1="442" x2="{cx}" y2="470" {LINE}/>')

fw=62; r=fw/2
fingers=[(cx-124,488),(cx-62,470),(cx,486),(cx+62,530)]   # (左端x, 指先の上y) 人差し指→小指
x0=fingers[0][0]; xr_last=fingers[-1][0]+fw
d=f'M {cx-92} 1080 L {cx-100} 860 C {cx-104} 845 {cx-108} 832 {cx-114} 822 '
# 親指（左上に伸びる。外側→先の丸み→内側で人差し指の付け根へ）
d+=f'L {cx-221.7} 669.4 A 33 33 0 0 1 {cx-168.3} 630.6 L {x0} 692 '
# 4本の指（隙間なし）
d+=f'L {x0} {fingers[0][1]+r} '
for i,(xl,yt) in enumerate(fingers):
    d+=f'A {r} {r} 0 0 1 {xl+fw} {yt+r} '
    if i+1<len(fingers):
        d+=f'L {xl+fw} {fingers[i+1][1]+r} '
# 小指の外側→手のひら→手首
d+=f'L {xr_last} 700 C {xr_last} 790 {cx+120} 830 {cx+105} 870 L {cx+98} 1080'
a(f'<path d="{d}" {FILL}/>')
# 指の境目の線（谷から下へ）
for i in range(len(fingers)-1):
    xb=fingers[i][0]+fw; yv=max(fingers[i][1],fingers[i+1][1])+r
    a(f'<line x1="{xb}" y1="{yv}" x2="{xb}" y2="{yv+110}" {LINE}/>')
# 親指の付け根の線
a(f'<path d="M {x0} 700 C {x0+2} 730 {x0+8} 752 {x0+18} 770" {LINE}/>')

# ================= 右: ノートPCとトラックパッドを触る手 =================
lx=1400
def lerp(p,q,t): return (p[0]+(q[0]-p[0])*t, p[1]+(q[1]-p[1])*t)
# 画面
a(f'<path d="{round_poly([(lx-235,320),(lx+235,320),(lx+195,560),(lx-195,560)],26)}" {FILL}/>')
a(f'<path d="{round_poly([(lx-195,352),(lx+195,352),(lx+167,530),(lx-167,530)],12)}" {LINE}/>')
# 本体
bTL,bTR,bBR,bBL=(lx-195,576),(lx+195,576),(lx+270,835),(lx-270,835)
a(f'<path d="{round_poly([bTL,bTR,bBR,bBL],26)}" {FILL}/>')
def bp(u,v):
    return lerp(lerp(bTL,bBL,v),lerp(bTR,bBR,v),u)
# キーボード（角の丸いキーを並べる）
k0,k1,ku0,ku1=0.09,0.52,0.08,0.92
rows=[9,9,8,5]
gap=0.012
for i,n in enumerate(rows):
    v0=k0+(k1-k0)*i/len(rows)+gap*1.6; v1=k0+(k1-k0)*(i+1)/len(rows)-gap*1.6
    if i==3:
        cells=[(ku0,0.27),(0.27,0.73),(0.73,ku1)]
    else:
        cells=[(ku0+(ku1-ku0)*j/n,ku0+(ku1-ku0)*(j+1)/n) for j in range(n)]
    for u0,u1 in cells:
        q=[bp(u0+gap,v0),bp(u1-gap,v0),bp(u1-gap,v1),bp(u0+gap,v1)]
        a(f'<path d="{round_poly(q,5)}" fill="#fff" stroke="none"/>')
# トラックパッド
a(f'<path d="{round_poly([bp(0.33,0.61),bp(0.67,0.61),bp(0.67,0.92),bp(0.33,0.92)],14)}" {LINE}/>')

# 指さす手（一筆書き）
fw2=64; r2=fw2/2
fx=lx+10; fy=bp(0.5,0.76)[1]-r2   # 人差し指の先
kn=[(fx+r2,40,905),(None,38,915),(None,34,935)]  # 中指・薬指・小指のこぶし（幅=2r, 上y）
d=f'M {fx-r2} 975 L {fx-r2} {fy+r2} A {r2} {r2} 0 0 1 {fx+r2} {fy+r2} '
x=fx+r2
for i,(_,rr,yt) in enumerate(kn):
    d+=f'L {x} {yt+rr} A {rr} {rr} 0 0 1 {x+2*rr} {yt+rr} '
    x+=2*rr
d+=f'L {x} 985 C {x} 1025 {x-15} 1050 {x-22} 1080 '
d+=f'L {fx-85} 1080 '
# 親指（左上に伸びる）
d+=f'C {fx-90} 1050 {fx-110} 1030 {fx-145} 995 '
d+=f'L {fx-185} 955 A 32 32 0 0 1 {fx-140} 910 L {fx-r2} 975'
a(f'<path d="{d}" {FILL}/>')
# 境目の線
x=fx+r2
for i,(_,rr,yt) in enumerate(kn):
    ytop=max(yt+rr, (kn[i-1][2]+kn[i-1][1]) if i>0 else fy)
    a(f'<line x1="{x}" y1="{(yt+rr) if i>0 else 940}" x2="{x}" y2="{(yt+rr)+55 if i>0 else 1000}" {LINE}/>')
    x+=2*rr
a('</svg>')
open('controls_panel.svg','w').write('\n'.join(o))
