# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# アクタの大きさ・引き伸ばしに関係なく、ワールド全体で同じ大きさで模様をくり返すマテリアルを作る UE の Python スクリプト
# （スレッド『グレーの床を石の床に置き換える』2026-12-25）。
# UE 標準のマテリアル関数 WorldAlignedTexture / WorldAlignedNormal で、メッシュの UV ではなくワールド座標で貼る
# （テンプレートのグレーのグリッドと同じ考え方）。
#   1. マテリアル M_WorldAligned を作る
#      テクスチャのパラメータ名は Fab の M_MS_Base / M_MS_Srf と同じ（BaseColorTexture / NormalTexture / MetallicRoughnessTexture）
#      MetallicRoughnessTexture は Megascans の ORM（R: AO、G: ラフネス、B: メタリック）として読む
#      TileSize: 模様が1回くり返す大きさ（cm）。小さくすると石が小さくなる
#      [12/25] 前後関係を見やすくするための2つ（スレッド同上）
#      SideBrightness: 横を向いた面（箱の側面・壁）の明るさ。上を向いた面は 1、真横・下向きはこの値（初期値 0.55）
#      Color: アクタが色を付けるためのパラメータ（BallRoom の FloorColor / WallColor など。C++ が "Color" に書き込む）
#             色 = テクスチャ × Lerp(1, Color × ColorScale, ColorAmount)。初期値 Color 0.5・ColorScale 2 なら色は変わらない
#   2. マテリアル インスタンス MI_StoneFloor_World を作り、中品質版の石の床のテクスチャを入れる
#      （大きさなどの調整はこちらで行う。もう一度実行しても調整値は残す）
# このあと Scripts/ReplaceGrayMaterial.py を実行すると、レベルの石の床がこの MI に置き換わる。
# 実行: エディタの「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。
# テスト用: 環境変数 WORLD_ALIGNED_DRY_RUN=1 で UnrealEditor-Cmd -run=pythonscript から実行すると、保存しない。
import os
import unreal

FOLDER = "/Game/Materials/WorldAligned"
MAT_NAME = "M_WorldAligned"
MI_NAME = "MI_StoneFloor_World"

TEX_FOLDER = "/Game/Fab/Megascans/3D/Roman_Stone_Floor_tkkrcayfa/Medium/tkkrcayfa_tier_2/Textures/"
TEX_B = TEX_FOLDER + "T_tkkrcayfa_2K_B"
TEX_N = TEX_FOLDER + "T_tkkrcayfa_2K_N"
TEX_ORM = TEX_FOLDER + "T_tkkrcayfa_2K_ORM"

WAT_PATH = "/Engine/Functions/Engine_MaterialFunctions01/Texturing/WorldAlignedTexture"
WAN_PATH = "/Engine/Functions/Engine_MaterialFunctions01/Texturing/WorldAlignedNormal"

DEFAULT_TILE_SIZE = 200.0   # cm

DRY_RUN = os.environ.get("WORLD_ALIGNED_DRY_RUN") == "1"

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def full(name):
    return FOLDER + "/" + name


def must_load(path):
    asset = unreal.load_asset(path)
    if asset is None:
        raise RuntimeError("読み込めません: " + path)
    return asset


def link(a, a_out, b, b_in):
    if not MEL.connect_material_expressions(a, a_out, b, b_in):
        raise RuntimeError("つなげません: {}.{} -> {}.{}".format(a.get_name(), a_out, b.get_name(), b_in))


def make_material(tex_b, tex_n, tex_orm):
    path = full(MAT_NAME)
    if EAL.does_asset_exist(path):
        mat = must_load(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = TOOLS.create_asset(MAT_NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def E(cls, x, y):
        return MEL.create_material_expression(mat, cls, x, y)

    def tex_param(name, tex, sampler, x, y):
        e = E(unreal.MaterialExpressionTextureObjectParameter, x, y)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("texture", tex)
        e.set_editor_property("sampler_type", sampler)
        return e

    def func(path, x, y):
        e = E(unreal.MaterialExpressionMaterialFunctionCall, x, y)
        e.set_editor_property("material_function", must_load(path))
        return e

    size = E(unreal.MaterialExpressionScalarParameter, -900, 0)
    size.set_editor_property("parameter_name", "TileSize")
    size.set_editor_property("default_value", DEFAULT_TILE_SIZE)

    contrast = E(unreal.MaterialExpressionScalarParameter, -900, 120)
    contrast.set_editor_property("parameter_name", "ProjectionContrast")
    contrast.set_editor_property("default_value", 1.0)

    tint = E(unreal.MaterialExpressionVectorParameter, -300, -300)
    tint.set_editor_property("parameter_name", "BaseColorTint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))

    b = tex_param("BaseColorTexture", tex_b, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -900, -300)
    n = tex_param("NormalTexture", tex_n, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -900, 300)
    # ORM のテクスチャは圧縮が Masks なので、サンプラーも Masks にする（ちがうとコンパイルに失敗して灰色の既定マテリアルになる）
    orm = tex_param("MetallicRoughnessTexture", tex_orm, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -900, 600)

    wat_b = func(WAT_PATH, -550, -300)
    wan = func(WAN_PATH, -550, 300)
    wat_orm = func(WAT_PATH, -550, 600)
    for f, t in ((wat_b, b), (wan, n), (wat_orm, orm)):
        link(t, "", f, "TextureObject")
        link(size, "", f, "TextureSize")
        link(contrast, "", f, "ProjectionTransitionContrast")

    mul = E(unreal.MaterialExpressionMultiply, -200, -300)
    link(wat_b, "XYZ Texture", mul, "A")
    link(tint, "", mul, "B")

    # アクタが付ける色（"Color"）: Lerp(1, Color × ColorScale, ColorAmount) を掛ける
    color = E(unreal.MaterialExpressionVectorParameter, -900, -700)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1))
    color_scale = E(unreal.MaterialExpressionScalarParameter, -900, -580)
    color_scale.set_editor_property("parameter_name", "ColorScale")
    color_scale.set_editor_property("default_value", 2.0)
    color_amount = E(unreal.MaterialExpressionScalarParameter, -900, -500)
    color_amount.set_editor_property("parameter_name", "ColorAmount")
    color_amount.set_editor_property("default_value", 1.0)
    one = E(unreal.MaterialExpressionConstant, -600, -760)
    one.set_editor_property("r", 1.0)
    color_rgb = E(unreal.MaterialExpressionComponentMask, -700, -700)
    color_rgb.set_editor_property("r", True)
    color_rgb.set_editor_property("g", True)
    color_rgb.set_editor_property("b", True)
    link(color, "", color_rgb, "")
    scaled = E(unreal.MaterialExpressionMultiply, -600, -680)
    link(color_rgb, "", scaled, "A")
    link(color_scale, "", scaled, "B")
    color_lerp = E(unreal.MaterialExpressionLinearInterpolate, -450, -700)
    link(one, "", color_lerp, "A")
    link(scaled, "", color_lerp, "B")
    link(color_amount, "", color_lerp, "Alpha")
    colored = E(unreal.MaterialExpressionMultiply, -100, -400)
    link(mul, "", colored, "A")
    link(color_lerp, "", colored, "B")

    # 面の向き: 上向き 1、横・下向き SideBrightness
    side = E(unreal.MaterialExpressionScalarParameter, -900, -1000)
    side.set_editor_property("parameter_name", "SideBrightness")
    side.set_editor_property("default_value", 0.55)
    normal_ws = E(unreal.MaterialExpressionVertexNormalWS, -900, -900)
    up = E(unreal.MaterialExpressionComponentMask, -700, -900)
    up.set_editor_property("b", True)
    link(normal_ws, "", up, "")
    up_sat = E(unreal.MaterialExpressionSaturate, -600, -900)
    link(up, "", up_sat, "")
    one2 = E(unreal.MaterialExpressionConstant, -600, -1000)
    one2.set_editor_property("r", 1.0)
    face = E(unreal.MaterialExpressionLinearInterpolate, -450, -950)
    link(side, "", face, "A")
    link(one2, "", face, "B")
    link(up_sat, "", face, "Alpha")
    shaded = E(unreal.MaterialExpressionMultiply, 0, -400)
    link(colored, "", shaded, "A")
    link(face, "", shaded, "B")

    mask_ao = E(unreal.MaterialExpressionComponentMask, -200, 500)
    mask_ao.set_editor_property("r", True)
    mask_r = E(unreal.MaterialExpressionComponentMask, -200, 600)
    mask_r.set_editor_property("g", True)
    mask_m = E(unreal.MaterialExpressionComponentMask, -200, 700)
    mask_m.set_editor_property("b", True)
    for m in (mask_ao, mask_r, mask_m):
        link(wat_orm, "XYZ Texture", m, "")

    MEL.connect_material_property(shaded, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(wan, "XYZ Texture", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(mask_ao, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(mask_r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(mask_m, "", unreal.MaterialProperty.MP_METALLIC)

    MEL.layout_material_expressions(mat)
    MEL.recompile_material(mat)
    return mat


def make_instance(mat, tex_b, tex_n, tex_orm):
    path = full(MI_NAME)
    if EAL.does_asset_exist(path):
        mi = must_load(path)
    else:
        mi = TOOLS.create_asset(MI_NAME, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, mat)
    MEL.set_material_instance_texture_parameter_value(mi, "BaseColorTexture", tex_b)
    MEL.set_material_instance_texture_parameter_value(mi, "NormalTexture", tex_n)
    MEL.set_material_instance_texture_parameter_value(mi, "MetallicRoughnessTexture", tex_orm)
    MEL.update_material_instance(mi)
    return mi


def main():
    tex_b = must_load(TEX_B)
    tex_n = must_load(TEX_N)
    tex_orm = must_load(TEX_ORM)
    mat = make_material(tex_b, tex_n, tex_orm)
    mi = make_instance(mat, tex_b, tex_n, tex_orm)
    if DRY_RUN:
        unreal.log_warning("MakeWorldAlignedMaterial: 試運転なので保存しません（式 {} 個）".format(MEL.get_num_material_expressions(mat)))
        return
    EAL.save_asset(mat.get_path_name())
    EAL.save_asset(mi.get_path_name())
    unreal.log("MakeWorldAlignedMaterial: 保存しました " + full(MAT_NAME) + " / " + full(MI_NAME))


main()
