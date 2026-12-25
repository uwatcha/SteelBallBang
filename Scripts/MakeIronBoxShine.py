# Author: Claude
# 鉄箱を目立たせる「虹色が流れて縁が光る」重ね塗り用マテリアルを作り、BP の鉄箱に設定する（スレッド『鉄箱の虹エフェクト』2026-12-25）。
# UE 標準の Overlay Material（StaticMesh の上にもう1枚重ねて描くマテリアル）を使うので、元の金属の見た目はそのまま残る。
# 作るもの:
#   /Game/Materials/IronBox/M_IronBoxShine  … 加算・Unlit のマテリアル（テクスチャ不要）
#   /Game/Materials/IronBox/MI_IronBoxShine … 調整用のインスタンス（これを鉄箱の Overlay Material に入れる）
# 見た目: 箱の縁取りとふちの光はいつも細く光り（形がはっきり見える）、液体のような不規則な形のエリアが表面に複数ゆっくり這い回る。
#         エリアの中はうっすら色が付き、輪郭が光り、小さなきらめきが瞬く。エリアの外の面は元の鉄のまま。
#         色は場所ではなく時間で、虹の色が順にグラデーションで切り替わる。面の中央は薄く、縁を強くして、元の見た目を邪魔しない。
# パラメータ（MI_IronBoxShine で調整）:
#   Brightness       全体の明るさ
#   HueSpeed         虹の色が切り替わる速さ（1 で 1 秒に一周）
#   Saturation       虹色の彩度（1 = 元の鮮やかさ、0 = 白）
#   Tint             虹色に掛ける色（白 = そのまま）
#   LiquidScale      エリアの大きさと数（大きいほど小さなエリアがたくさん。1/cm 単位の係数）
#   AreaThreshold    エリアの占める広さ（大きいほどエリアが少なく小さい。0.4〜0.65 くらい）
#   AreaSoftness     エリアの境目のぼかし
#   FlowSpeed        エリアが這う速さ
#   WarpStrength     エリアの形のうねりの強さ（大きいほどぐにゃぐにゃ）
#   AreaFill         エリアの中のうっすらした光の明るさ
#   AreaRimWidth     エリアの輪郭の光の太さ
#   AreaRimIntensity エリアの輪郭の光の明るさ
#   EdgeWidth        箱の縁取りの太さ（面の端から何割までを光らせるか 0〜0.5）
#   EdgeIntensity    箱の縁取りの明るさ（いつも光る）
#   FresnelExponent  斜めから見た面のふちの光の広がり（大きいほど細い）
#   FresnelIntensity 同じ光の明るさ（いつも光る）
#   SparkleScale     きらめきの細かさ（大きいほど小さく多い。1/cm 単位の係数）
#   SparkleThreshold きらめきの少なさ（大きいほど少ない。0.7〜0.9）
#   SparkleSpeed     きらめきが瞬く速さ
#   SparkleIntensity きらめきの明るさ（白く光る。エリアの中だけ）
# 実行: エディタの「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。
#       （テスト用: UnrealEditor-Cmd <uproject> -run=pythonscript -script="<このファイル> --dry-run" で保存せずに作れるか確かめる）
import sys
import unreal

DRY_RUN = "--dry-run" in " ".join(sys.argv)

PATH = "/Game/Materials/IronBox" if not DRY_RUN else "/Game/_ClaudeDryRun"
NAME = "M_IronBoxShine"
MI_NAME = "MI_IronBoxShine"
FULL = PATH + "/" + NAME
MI_FULL = PATH + "/" + MI_NAME
BP_PATH = "/Game/Blueprints/Gimmicks/BallIronBox"

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

if EAL.does_asset_exist(FULL):
    mat = EAL.load_asset(FULL)
    MEL.delete_all_material_expressions(mat)
else:
    mat = TOOLS.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())

# 加算・Unlit・両面なし。重ね塗りなので影も落とさない
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)


def E(cls, x, y):
    return MEL.create_material_expression(mat, cls, x, y)


def scalar(name, value, x, y, group="Shine"):
    e = E(unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    e.set_editor_property("group", group)
    return e


def vector(name, value, x, y, group="Shine"):
    e = E(unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(*value))
    e.set_editor_property("group", group)
    return e


def const3(value, x, y):
    e = E(unreal.MaterialExpressionConstant3Vector, x, y)
    e.set_editor_property("constant", unreal.LinearColor(value[0], value[1], value[2], 1.0))
    return e


def set_mask(e, keep):
    # ComponentMask は既定で R・G がオンなので、4つとも明示的に設定する
    for c in ("r", "g", "b", "a"):
        e.set_editor_property(c, c in keep)


def link(a, a_out, b, b_in):
    if not MEL.connect_material_expressions(a, a_out, b, b_in):
        raise RuntimeError("接続に失敗: %s.%s -> %s.%s" % (a.get_name(), a_out, b.get_name(), b_in))


def op(cls, a, b, x, y, a_out="", b_out=""):
    e = E(cls, x, y)
    link(a, a_out, e, "A")
    link(b, b_out, e, "B")
    return e


def unary(cls, a, x, y, a_out=""):
    e = E(cls, x, y)
    link(a, a_out, e, "")
    return e


# ----- パラメータ -----
brightness = scalar("Brightness", 0.6, -400, -400)
hue_speed = scalar("HueSpeed", 0.1, -2600, -600, "Rainbow")
saturation = scalar("Saturation", 0.6, -1200, -750, "Rainbow")
tint = vector("Tint", (1.0, 1.0, 1.0, 1.0), -800, -650, "Rainbow")
edge_width = scalar("EdgeWidth", 0.025, -2600, 0, "Edge")
edge_int = scalar("EdgeIntensity", 1.2, -1000, 0, "Edge")
fres_exp = scalar("FresnelExponent", 4.0, -1600, 300, "Edge")
fres_int = scalar("FresnelIntensity", 0.2, -1000, 300, "Edge")
liq_scale = scalar("LiquidScale", 0.02, -3300, 500, "Area")
flow_speed = scalar("FlowSpeed", 0.2, -3300, 650, "Area")
warp_str = scalar("WarpStrength", 1.2, -3300, 800, "Area")
area_th = scalar("AreaThreshold", 0.6, -1700, 700, "Area")
area_soft = scalar("AreaSoftness", 0.03, -1700, 850, "Area")
area_fill = scalar("AreaFill", 0.05, -1000, 850, "Area")
sp_scale = scalar("SparkleScale", 0.08, -3300, 1300, "Sparkle")
sp_th = scalar("SparkleThreshold", 0.8, -1700, 1300, "Sparkle")
sp_speed = scalar("SparkleSpeed", 1.5, -3300, 1450, "Sparkle")
sp_int = scalar("SparkleIntensity", 2.0, -1000, 1300, "Sparkle")
rim_w = scalar("AreaRimWidth", 0.025, -1700, 1000, "Area")
rim_int = scalar("AreaRimIntensity", 0.2, -1000, 1000, "Area")

time = E(unreal.MaterialExpressionTime, -2900, -200)
wpos = E(unreal.MaterialExpressionWorldPosition, -2900, -350)

# ----- 液体の模様: ノイズで位置をずらしてからもう一度ノイズを取る（ドメインワープ） -----
#       p  = WorldPos * LiquidScale
#       n1 = noise(p + FlowDir1 * Time * FlowSpeed)
#       n2 = noise(p + n1 * WarpStrength + FlowDir2 * Time * FlowSpeed)   ← 0〜1、ゆっくりうねりながら這う
def noise3(pos_expr, levels, x, y):
    n = E(unreal.MaterialExpressionNoise, x, y)
    n.set_editor_property("scale", 1.0)
    n.set_editor_property("levels", levels)
    n.set_editor_property("output_min", 0.0)
    n.set_editor_property("output_max", 1.0)
    link(pos_expr, "", n, "World Position")
    return n


lq_p = op(unreal.MaterialExpressionMultiply, wpos, liq_scale, -3000, 600)
lq_ft = op(unreal.MaterialExpressionMultiply, time, flow_speed, -3000, 750)
lq_d1 = op(unreal.MaterialExpressionMultiply, lq_ft, const3((0.3, 0.7, 0.5), -3200, 1100), -2800, 800)
lq_d2 = op(unreal.MaterialExpressionMultiply, lq_ft, const3((-0.6, 0.2, -0.4), -3200, 1250), -2800, 950)
lq_p1 = op(unreal.MaterialExpressionAdd, lq_p, lq_d1, -2650, 650)
lq_n1 = noise3(lq_p1, 3, -2500, 650)
lq_w = op(unreal.MaterialExpressionMultiply, lq_n1, warp_str, -2300, 750)
lq_p2a = op(unreal.MaterialExpressionAdd, lq_p, lq_w, -2150, 700)
lq_p2 = op(unreal.MaterialExpressionAdd, lq_p2a, lq_d2, -2000, 800)
lq_n2 = noise3(lq_p2, 4, -1850, 800)

# ----- 虹色: 場所によらず時間だけで色相を回す。t = Time * HueSpeed -----
#       color = 0.5 + 0.5 * cos(2π (t + (0, 1/3, 2/3)))  → 赤→黄→緑→水色→青→紫→赤 と順になめらかに変わる
hue_sum = op(unreal.MaterialExpressionMultiply, time, hue_speed, -2050, -550)
phase = const3((0.0, 1.0 / 3.0, 2.0 / 3.0), -2000, -650)
hue_v = op(unreal.MaterialExpressionAdd, hue_sum, phase, -1800, -550)
cosn = E(unreal.MaterialExpressionCosine, -1600, -550)
cosn.set_editor_property("period", 1.0)
link(hue_v, "", cosn, "")
half_c = E(unreal.MaterialExpressionMultiply, -1400, -550)
half_c.set_editor_property("const_b", 0.5)
link(cosn, "", half_c, "A")
rainbow = E(unreal.MaterialExpressionAdd, -1200, -550)
rainbow.set_editor_property("const_b", 0.5)
link(half_c, "", rainbow, "A")
# 彩度: 白と虹色の間を Saturation で混ぜる（1 = 元の虹色、0 = 白）
rainbow_s = E(unreal.MaterialExpressionLinearInterpolate, -1000, -550)
rainbow_s.set_editor_property("const_a", 1.0)
link(rainbow, "", rainbow_s, "B")
link(saturation, "", rainbow_s, "Alpha")
rainbow_t = op(unreal.MaterialExpressionMultiply, rainbow_s, tint, -600, -550)

# ----- 縁取り: UV の端（エンジンの Cube は面ごとに UV 0〜1） -----
#       d = max(|u-0.5|, |v-0.5|) * 2  → 端で 1
#       edge = smoothstep(1 - 2*EdgeWidth, 1, d)
uv = E(unreal.MaterialExpressionTextureCoordinate, -2900, 100)
uv_c = E(unreal.MaterialExpressionSubtract, -2700, 100)
uv_c.set_editor_property("const_b", 0.5)
link(uv, "", uv_c, "A")
uv_abs = unary(unreal.MaterialExpressionAbs, uv_c, -2500, 100)
uv_r = E(unreal.MaterialExpressionComponentMask, -2300, 50)
set_mask(uv_r, "r")
link(uv_abs, "", uv_r, "")
uv_g = E(unreal.MaterialExpressionComponentMask, -2300, 150)
set_mask(uv_g, "g")
link(uv_abs, "", uv_g, "")
uv_max = op(unreal.MaterialExpressionMax, uv_r, uv_g, -2100, 100)
uv_d = E(unreal.MaterialExpressionMultiply, -1900, 100)
uv_d.set_editor_property("const_b", 2.0)
link(uv_max, "", uv_d, "A")
ew2 = E(unreal.MaterialExpressionMultiply, -2400, 0)
ew2.set_editor_property("const_b", 2.0)
link(edge_width, "", ew2, "A")
ew_min = unary(unreal.MaterialExpressionOneMinus, ew2, -2200, 0)
edge_ss = E(unreal.MaterialExpressionSmoothStep, -1700, 50)
edge_ss.set_editor_property("const_max", 1.0)
link(ew_min, "", edge_ss, "Min")
link(uv_d, "", edge_ss, "Value")
edge = op(unreal.MaterialExpressionMultiply, edge_ss, edge_int, -800, 50)

# ----- ふちの光（Fresnel） -----
fres = E(unreal.MaterialExpressionFresnel, -1400, 300)
link(fres_exp, "", fres, "ExponentIn")
fresnel = op(unreal.MaterialExpressionMultiply, fres, fres_int, -800, 300)

# ----- 虹がかかるエリア: 液体の模様 n2 がしきい値を超えた所 -----
#       area = smoothstep(Th - Soft, Th + Soft, n2)
#       rim  = saturate(1 - |n2 - Th| / RimWidth)^2   ← エリアの輪郭だけ光る
a_lo = op(unreal.MaterialExpressionSubtract, area_th, area_soft, -1500, 750)
a_hi = op(unreal.MaterialExpressionAdd, area_th, area_soft, -1500, 850)
area = E(unreal.MaterialExpressionSmoothStep, -1300, 800)
link(a_lo, "", area, "Min")
link(a_hi, "", area, "Max")
link(lq_n2, "", area, "Value")
r_d = op(unreal.MaterialExpressionSubtract, lq_n2, area_th, -1500, 1000)
r_abs = unary(unreal.MaterialExpressionAbs, r_d, -1380, 1000)
r_div = op(unreal.MaterialExpressionDivide, r_abs, rim_w, -1260, 1000)
r_om = unary(unreal.MaterialExpressionOneMinus, r_div, -1140, 1000)
r_sat = unary(unreal.MaterialExpressionSaturate, r_om, -1020, 1000)
r_sq = op(unreal.MaterialExpressionMultiply, r_sat, r_sat, -900, 1000)
rim = op(unreal.MaterialExpressionMultiply, r_sq, rim_int, -780, 1000)

# ----- きらめき: 細かいノイズの高い所だけを点として光らせ、時間で Z 方向に流して瞬かせる（エリアの中だけ） -----
sp_p = op(unreal.MaterialExpressionMultiply, wpos, sp_scale, -3000, 1350)
sp_t = op(unreal.MaterialExpressionMultiply, time, sp_speed, -3000, 1500)
sp_d = op(unreal.MaterialExpressionMultiply, sp_t, const3((0.2, 0.1, 1.0), -3200, 1600), -2800, 1500)
sp_pos = op(unreal.MaterialExpressionAdd, sp_p, sp_d, -2650, 1400)
sp_n = noise3(sp_pos, 1, -2500, 1400)
sp_hi = E(unreal.MaterialExpressionAdd, -1500, 1350)
sp_hi.set_editor_property("const_b", 0.04)
link(sp_th, "", sp_hi, "A")
sp_ss = E(unreal.MaterialExpressionSmoothStep, -1300, 1400)
link(sp_th, "", sp_ss, "Min")
link(sp_hi, "", sp_ss, "Max")
link(sp_n, "", sp_ss, "Value")
sp_a = op(unreal.MaterialExpressionMultiply, sp_ss, area, -1100, 1400)
sparkle = op(unreal.MaterialExpressionMultiply, sp_a, sp_int, -900, 1400)

# ----- 合計: (edge + fresnel + AreaFill * area + rim) * rainbow * Brightness + sparkle（白） -----
#       縁取りとふちの光はいつも出す（形を見やすく）。面の中はエリアの所だけうっすら
fill = op(unreal.MaterialExpressionMultiply, area_fill, area, -500, 500)
sum1 = op(unreal.MaterialExpressionAdd, edge, fresnel, -600, 150)
sum2 = op(unreal.MaterialExpressionAdd, sum1, fill, -450, 350)
sum3 = op(unreal.MaterialExpressionAdd, sum2, rim, -300, 600)
col = op(unreal.MaterialExpressionMultiply, rainbow_t, sum3, -200, -200)
col_sp = op(unreal.MaterialExpressionAdd, col, sparkle, -120, 0)
emissive = op(unreal.MaterialExpressionMultiply, col_sp, brightness, -50, -300)

MEL.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(mat)

# ----- 調整用のインスタンス -----
if EAL.does_asset_exist(MI_FULL):
    mi = EAL.load_asset(MI_FULL)
else:
    mi = TOOLS.create_asset(MI_NAME, PATH, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
MEL.set_material_instance_parent(mi, mat)
MEL.clear_all_material_instance_parameters(mi)  # 初期値を変えたとき MI の古い上書きが残らないように

if DRY_RUN:
    unreal.log("MakeIronBoxShine: dry run OK (%d expressions)" % MEL.get_num_material_expressions(mat))
else:
    EAL.save_asset(FULL)
    EAL.save_asset(MI_FULL)
    unreal.log("MakeIronBoxShine: saved " + FULL + " / " + MI_FULL)

# ----- BP の鉄箱の Mesh に Overlay Material を設定 -----
bp = EAL.load_asset(BP_PATH)
done = False
if bp:
    sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        obj = lib.get_associated_object(lib.get_data(h))
        if isinstance(obj, unreal.StaticMeshComponent):
            obj.set_editor_property("overlay_material", mi)
            done = True
            unreal.log("MakeIronBoxShine: overlay set on " + obj.get_name())
    if done and not DRY_RUN:
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        EAL.save_asset(BP_PATH)
if not done:
    unreal.log_warning("MakeIronBoxShine: BP の Mesh に自動で設定できませんでした。BallIronBox の Mesh の「Overlay Material」に MI_IronBoxShine を手で入れてください")
