# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# 床に貼るデカール用のリング画像（T_Ring.png）を作るスクリプト。
# 白いリング＋透明な背景（アルファ付き）。色は UE のマテリアル側で掛ける。
# 使い方: python3 Scripts/MakeRingDecal.py [外側の半径 0〜1] [内側の半径 0〜1]
#   → Content/Textures/Decal/T_Ring.png に書き出す（512x512）
import sys
from pathlib import Path
from PIL import Image, ImageDraw

SIZE = 512
SUPER = 4  # 4 倍で描いて縮め、縁をなめらかにする
OUTER = float(sys.argv[1]) if len(sys.argv) > 1 else 0.95
INNER = float(sys.argv[2]) if len(sys.argv) > 2 else 0.80

big = SIZE * SUPER
alpha = Image.new("L", (big, big), 0)
draw = ImageDraw.Draw(alpha)
c = big / 2
for r, fill in ((OUTER, 255), (INNER, 0)):
    rr = r * big / 2
    draw.ellipse((c - rr, c - rr, c + rr, c + rr), fill=fill)
alpha = alpha.resize((SIZE, SIZE), Image.LANCZOS)

img = Image.new("RGBA", (SIZE, SIZE), (255, 255, 255, 0))
img.putalpha(alpha)
out = Path(__file__).resolve().parent.parent / "Content/Textures/Decal/T_Ring.png"
out.parent.mkdir(parents=True, exist_ok=True)
img.save(out)
print(out)
