# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# 画面左下の能力キー表示（BallAbilityHUDComponent）で使う、能力アイコンの「塗りつぶし」画像を作るスクリプト。
# 取得アイテム（カプセル）の中の画像の形（不透明な部分）を白で塗り、黒で縁取る。
# UE 側で色（Icon Color = 灰色）を掛けると、白い部分だけ灰色になる。
# 使い方: python3 Scripts/MakeAbilityHUDIcons.py  → Content/UI/HUD/ に PNG を書き出す
import os
from PIL import Image, ImageFilter

SIZE = 256        # 出力の大きさ (px)
PADDING = 12      # 縁から絵までの余白 (出力 px)
OUTLINE = 8       # 縁取りの太さ (出力 px)
ALPHA_THRESHOLD = 128

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT_DIR = os.path.join(ROOT, "Content", "UI", "HUD")

# (元の画像, 出力のファイル名)
ICONS = [
    ("Content/Textures/T_Magnet.png", "T_HUD_MagneticForce.png"),
    ("Content/Textures/T_Dash.png", "T_HUD_SpeedBooster.png"),
]


def make(src, dst):
    im = Image.open(os.path.join(ROOT, src)).convert("RGBA")
    alpha = im.getchannel("A")
    # 薄いゴミを除いた範囲で切り抜く（縁のなめらかさは元の透明度のまま残す）
    bbox = alpha.point(lambda a: 255 if a >= ALPHA_THRESHOLD else 0).getbbox()
    alpha = alpha.crop(bbox)

    # 縦横比を保って、余白と縁取りの内側に収める
    inner = SIZE - 2 * (PADDING + OUTLINE)
    scale = inner / max(alpha.width, alpha.height)
    w, h = max(1, round(alpha.width * scale)), max(1, round(alpha.height * scale))
    alpha = alpha.resize((w, h), Image.LANCZOS)

    shape = Image.new("L", (SIZE, SIZE), 0)
    shape.paste(alpha, ((SIZE - w) // 2, (SIZE - h) // 2))

    # 縁取り = 形を OUTLINE だけ太らせたもの
    outline = shape.filter(ImageFilter.MaxFilter(OUTLINE * 2 + 1)).filter(ImageFilter.GaussianBlur(0.8))

    out = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    out.paste(Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 255)), (0, 0), outline)
    out.paste(Image.new("RGBA", (SIZE, SIZE), (255, 255, 255, 255)), (0, 0), shape)

    os.makedirs(OUT_DIR, exist_ok=True)
    path = os.path.join(OUT_DIR, dst)
    out.save(path)
    print("wrote", os.path.normpath(path))


if __name__ == "__main__":
    for src, dst in ICONS:
        make(src, dst)
