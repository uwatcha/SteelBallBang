# Author: Claude
# バンパーの見た目用マテリアル M_BumperLook を作る（スレッド『バンパーの見た目を作る』2026-12-04）。
# テクスチャを使わず、ノイズでまだら・細い筋の質感を出す。座標はローカル位置なので、動くバンパーでも模様がずれない。
# パラメータ: Color / Metallic / Roughness / RoughnessVariation / ColorVariation / StreakAmount / NoiseScale / StreakScale
# 実行: エディタの「ツール」>「Python スクリプトを実行...」、または UnrealEditor-Cmd ... -run=pythonscript -script=<このファイル>
import unreal

PATH = "/Game/Materials/Bumper"
NAME = "M_BumperLook"
FULL = PATH + "/" + NAME

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary

if EAL.does_asset_exist(FULL):
    mat = EAL.load_asset(FULL)
    MEL.delete_all_material_expressions(mat)
else:
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())

def E(cls, x, y):
    return MEL.create_material_expression(mat, cls, x, y)

def scalar(name, value, x, y):
    e = E(unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    return e

def vector(name, value, x, y):
    e = E(unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(*value))
    return e

def link(a, a_out, b, b_in):
    MEL.connect_material_expressions(a, a_out, b, b_in)

def noise(pos_expr, levels, x, y):
    n = E(unreal.MaterialExpressionNoise, x, y)
    n.set_editor_property("scale", 1.0)
    n.set_editor_property("levels", levels)
    n.set_editor_property("output_min", 0.0)
    n.set_editor_property("output_max", 1.0)
    link(pos_expr, "", n, "Position")
    return n

# ----- パラメータ -----
color = vector("Color", (1.0, 0.25, 0.4, 1.0), -400, -300)
metallic = scalar("Metallic", 0.0, -400, 100)
rough = scalar("Roughness", 0.45, -400, 250)
rough_var = scalar("RoughnessVariation", 0.25, -900, 400)
color_var = scalar("ColorVariation", 0.12, -900, -150)
streak_amt = scalar("StreakAmount", 0.3, -1300, 150)
noise_scale = vector("NoiseScale", (0.04, 0.04, 0.04, 0.0), -2100, -100)
streak_scale = vector("StreakScale", (0.01, 0.01, 0.6, 0.0), -2100, 200)

# ----- ノイズ（まだら + 細い筋） -----
lp = E(unreal.MaterialExpressionLocalPosition, -2300, 50)

mask1 = E(unreal.MaterialExpressionComponentMask, -1900, -100)
for c in ("r", "g", "b"):
    mask1.set_editor_property(c, True)
link(noise_scale, "", mask1, "")
pos1 = E(unreal.MaterialExpressionMultiply, -1700, -50)
link(lp, "", pos1, "A")
link(mask1, "", pos1, "B")
n1 = noise(pos1, 4, -1500, -50)

mask2 = E(unreal.MaterialExpressionComponentMask, -1900, 200)
for c in ("r", "g", "b"):
    mask2.set_editor_property(c, True)
link(streak_scale, "", mask2, "")
pos2 = E(unreal.MaterialExpressionMultiply, -1700, 250)
link(lp, "", pos2, "A")
link(mask2, "", pos2, "B")
n2 = noise(pos2, 2, -1500, 250)

# N = lerp(まだら, 筋, StreakAmount)
mix = E(unreal.MaterialExpressionLinearInterpolate, -1100, 50)
link(n1, "", mix, "A")
link(n2, "", mix, "B")
link(streak_amt, "", mix, "Alpha")

# ----- ベースカラー = Color * lerp(1 - ColorVariation, 1, N) -----
one_minus = E(unreal.MaterialExpressionOneMinus, -700, -150)
link(color_var, "", one_minus, "")
shade = E(unreal.MaterialExpressionLinearInterpolate, -500, -100)
shade.set_editor_property("const_b", 1.0)
link(one_minus, "", shade, "A")
link(mix, "", shade, "Alpha")
base = E(unreal.MaterialExpressionMultiply, -200, -250)
link(color, "", base, "A")
link(shade, "", base, "B")

# ----- ラフネス = saturate(Roughness + (N - 0.5) * RoughnessVariation) -----
centered = E(unreal.MaterialExpressionSubtract, -700, 300)
centered.set_editor_property("const_b", 0.5)
link(mix, "", centered, "A")
rv = E(unreal.MaterialExpressionMultiply, -500, 350)
link(centered, "", rv, "A")
link(rough_var, "", rv, "B")
radd = E(unreal.MaterialExpressionAdd, -250, 280)
link(rough, "", radd, "A")
link(rv, "", radd, "B")
rsat = E(unreal.MaterialExpressionSaturate, -100, 280)
link(radd, "", rsat, "")

MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(metallic, "", unreal.MaterialProperty.MP_METALLIC)
MEL.connect_material_property(rsat, "", unreal.MaterialProperty.MP_ROUGHNESS)

MEL.recompile_material(mat)
EAL.save_asset(FULL)
unreal.log("MakeBumperMaterial: saved " + FULL)
