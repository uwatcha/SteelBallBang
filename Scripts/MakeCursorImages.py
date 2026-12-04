# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# ゲーム専用カーソルの画像（T_Cursor_Arrow.png / T_Cursor_Circle.png）を作るスクリプト。
# 白で塗り、黒で縁取る。UE 側で色（Cursor Color）を掛けると白い部分だけ色が変わる。
# 矢印は「上向き」。凹んだ点（基準点）は画像の (0.5, 0.6875) = (128, 176) px。
# 使い方: python3 Scripts/MakeCursorImages.py  → Content/UI/Cursor/ に PNG を書き出す
import os
from PIL import Image, ImageDraw

SIZE = 256          # 出力の大きさ (px)
SS = 4              # なめらかにするための拡大倍率
OUTLINE = 12        # 縁取りの太さ (出力 px)
OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "UI", "Cursor")

# 矢印の4点（出力 px）: 先端, 左の羽, 凹んだ点(基準点), 右の羽
ARROW = [(128, 14), (38, 236), (128, 176), (218, 236)]
CIRCLE_RADIUS = 104


def save(img, name):
    os.makedirs(OUT_DIR, exist_ok=True)
    img = img.resize((SIZE, SIZE), Image.LANCZOS)
    path = os.path.join(OUT_DIR, name)
    img.save(path)
    print("wrote", os.path.normpath(path))


def make_arrow():
    img = Image.new("RGBA", (SIZE * SS, SIZE * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    pts = [(x * SS, y * SS) for x, y in ARROW]
    d.polygon(pts, fill=(255, 255, 255, 255))
    w = OUTLINE * SS
    d.line(pts + [pts[0]], fill=(0, 0, 0, 255), width=w, joint="curve")
    for x, y in pts:  # 角を丸くする
        d.ellipse((x - w / 2, y - w / 2, x + w / 2, y + w / 2), fill=(0, 0, 0, 255))
    save(img, "T_Cursor_Arrow.png")


def make_circle():
    img = Image.new("RGBA", (SIZE * SS, SIZE * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    c = SIZE * SS / 2
    r = CIRCLE_RADIUS * SS
    w = OUTLINE * SS
    d.ellipse((c - r - w / 2, c - r - w / 2, c + r + w / 2, c + r + w / 2), fill=(0, 0, 0, 255))
    d.ellipse((c - r + w / 2, c - r + w / 2, c + r - w / 2, c + r - w / 2), fill=(255, 255, 255, 255))
    save(img, "T_Cursor_Circle.png")


if __name__ == "__main__":
    make_arrow()
    make_circle()
