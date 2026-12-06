# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# 床に貼る白黒のスタートライン（市松模様）のデカールを作る UE の Python スクリプト
# （スレッド『白黒のスタートラインのデカールを作る』2026-12-06）。
# 模様は画像を使わず、マテリアルの中で UV をマス数で区切って描く。
#   1. デカール用マテリアル M_CheckerDecal を作る（Deferred Decal / Translucent）
#      パラメータ: Columns（長さ方向のマス数）・Rows（幅方向のマス数）・ColorA / ColorB（2色）
#                  Opacity（濃さ）・Roughness（ツヤ）
#   2. マテリアル インスタンス MI_StartLine を作る（数値はこちらで調整する）
#   3. ビューポートのカメラが見ている先の床に、デカール アクタ StartLine を1つ置く
#      1マスの大きさ = Decal Size ÷ マス数。Decal Size の Z が長さ（Columns）、Y が幅（Rows）、X は投影の深さ。
#      置くときは SQUARE_SIZE cm の正方形になる大きさにする。
# 実行: エディタの「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。
#       もう一度実行すると、1・2 は作り直し（MI の調整値は残す）、3 はデカールをもう1つ置く。
# 置いたあとはレベルを保存する（Cmd+S）。
import os
import unreal

FOLDER = "/Game/Textures/Decal"
MAT_NAME = "M_CheckerDecal"
MI_NAME = "MI_StartLine"

COLUMNS = 16          # 長さ方向のマス数（マテリアルの既定値にもなる）
ROWS = 2              # 幅方向のマス数
SQUARE_SIZE = 25.0    # 置くときの1マスの大きさ（cm）
DECAL_DEPTH = 32.0    # 投影の深さ（cm）
TRACE_DISTANCE = 100000.0
FALLBACK_DISTANCE = 1000.0

# DRY_RUN = True のときは保存も配置もしない（コマンドレットでの試運転用）
DRY_RUN = os.environ.get("CHECKER_DECAL_DRY_RUN") == "1"

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def full(name):
    return FOLDER + "/" + name


def save(path):
    if not DRY_RUN:
        EAL.save_asset(path, only_if_is_dirty=False)


# ---------- 1. マテリアル ----------
def make_material():
    path = full(MAT_NAME)
    if EAL.does_asset_exist(path):
        mat = EAL.load_asset(path)
        MEL.delete_all_material_expressions(mat)
    else:
        mat = TOOLS.create_asset(MAT_NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

    def E(cls, x, y):
        return MEL.create_material_expression(mat, cls, x, y)

    def link(a, a_out, b, b_in):
        if not MEL.connect_material_expressions(a, a_out, b, b_in):
            raise RuntimeError("SetupStartLineDecal: ノードをつなげませんでした: %s -> %s.%s" % (a.get_name(), b.get_name(), b_in))

    def scalar(name, value, x, y):
        e = E(unreal.MaterialExpressionScalarParameter, x, y)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("default_value", value)
        return e

    def vector(name, color, x, y):
        e = E(unreal.MaterialExpressionVectorParameter, x, y)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("default_value", color)
        return e

    def mask(src, r, g, x, y):
        e = E(unreal.MaterialExpressionComponentMask, x, y)
        e.set_editor_property("r", r)
        e.set_editor_property("g", g)
        e.set_editor_property("b", False)
        e.set_editor_property("a", False)
        link(src, "", e, "")
        return e

    # マス番号 = floor(UV × (Columns, Rows))
    uv = E(unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    columns = scalar("Columns", float(COLUMNS), -1400, 120)
    rows = scalar("Rows", float(ROWS), -1400, 240)
    counts = E(unreal.MaterialExpressionAppendVector, -1200, 160)
    link(columns, "", counts, "A")
    link(rows, "", counts, "B")
    scaled = E(unreal.MaterialExpressionMultiply, -1050, 40)
    link(uv, "", scaled, "A")
    link(counts, "", scaled, "B")
    cell = E(unreal.MaterialExpressionFloor, -900, 40)
    link(scaled, "", cell, "")

    # (横の番号 + 縦の番号) を 2 で割った余り → 0 と 1 が交互に並ぶ
    cx = mask(cell, True, False, -750, 0)
    cy = mask(cell, False, True, -750, 120)
    s = E(unreal.MaterialExpressionAdd, -600, 40)
    link(cx, "", s, "A")
    link(cy, "", s, "B")
    two = E(unreal.MaterialExpressionConstant, -600, 160)
    two.set_editor_property("r", 2.0)
    checker = E(unreal.MaterialExpressionFmod, -450, 60)
    link(s, "", checker, "A")
    link(two, "", checker, "B")

    color_a = vector("ColorA", unreal.LinearColor(0.0, 0.0, 0.0, 1.0), -450, -300)
    color_b = vector("ColorB", unreal.LinearColor(1.0, 1.0, 1.0, 1.0), -450, -150)
    color = E(unreal.MaterialExpressionLinearInterpolate, -200, -150)
    link(color_a, "", color, "A")
    link(color_b, "", color, "B")
    link(checker, "", color, "Alpha")

    opacity = scalar("Opacity", 1.0, -200, 200)
    roughness = scalar("Roughness", 0.8, -200, 80)

    for node, prop in ((color, unreal.MaterialProperty.MP_BASE_COLOR),
                       (roughness, unreal.MaterialProperty.MP_ROUGHNESS),
                       (opacity, unreal.MaterialProperty.MP_OPACITY)):
        if not MEL.connect_material_property(node, "", prop):
            raise RuntimeError("SetupStartLineDecal: マテリアルの入力につなげませんでした: " + str(prop))

    MEL.recompile_material(mat)
    save(path)
    return mat


# ---------- 2. マテリアル インスタンス ----------
def make_instance(mat):
    path = full(MI_NAME)
    if EAL.does_asset_exist(path):
        mi = EAL.load_asset(path)
    else:
        mi = TOOLS.create_asset(MI_NAME, FOLDER, unreal.MaterialInstanceConstant,
                                unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, mat)
    MEL.update_material_instance(mi)
    save(path)
    return mi


# ---------- 3. デカール アクタを置く ----------
def camera_info():
    ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    info = ues.get_level_viewport_camera_info()
    if not info:
        return None
    if len(info) == 3:  # (成功したか, 位置, 回転) の形で返る版
        if not info[0]:
            return None
        info = info[1:]
    return info[0], info[1]


def place_decal(mi):
    ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = ues.get_editor_world()
    cam = camera_info()
    if world is None or cam is None:
        unreal.log_warning("SetupStartLineDecal: ビューポートのカメラが取れないので、デカールは置きませんでした")
        return None
    cam_loc, cam_rot = cam
    forward = cam_rot.get_forward_vector()
    end = cam_loc + forward * TRACE_DISTANCE

    hit = unreal.SystemLibrary.line_trace_single(
        world, cam_loc, end, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [],
        unreal.DrawDebugTrace.NONE, True)
    if hit:
        t = hit.to_tuple()
        location = t[5]          # impact_point
        normal = t[7]            # impact_normal
    else:
        location = cam_loc + forward * FALLBACK_DISTANCE
        normal = unreal.Vector(0.0, 0.0, 1.0)
        unreal.log_warning("SetupStartLineDecal: カメラの先に床が無いので、カメラの前に置きました")

    # デカールはローカルの X 軸の向きへ投影する → 床の法線の逆向きに X を向ける（平らな床なら Pitch -90）
    rotation = unreal.MathLibrary.make_rot_from_x(normal * -1.0)

    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actor = eas.spawn_actor_from_class(unreal.DecalActor, location, rotation)
    actor.set_actor_label("StartLine")
    decal = actor.get_component_by_class(unreal.DecalComponent)
    decal.set_decal_material(mi)
    # デカールの UV は U = ローカル Z、V = ローカル Y → Z が Columns、Y が Rows
    # DecalSize は半分の大きさ（box extent）なので 0.5 倍する → 1マス = SQUARE_SIZE cm、深さ = DECAL_DEPTH cm
    decal.set_editor_property("decal_size", unreal.Vector(DECAL_DEPTH * 0.5, SQUARE_SIZE * ROWS * 0.5, SQUARE_SIZE * COLUMNS * 0.5))
    decal.set_editor_property("fade_screen_size", 0.0)
    eas.set_selected_level_actors([actor])
    unreal.log("SetupStartLineDecal: StartLine を置きました: " + str(location))
    return actor


def main():
    mat = make_material()
    mi = make_instance(mat)
    if DRY_RUN:
        for name in ("UnrealEditorSubsystem", "EditorActorSubsystem", "DecalActor", "DecalComponent"):
            assert hasattr(unreal, name), name
        out = os.environ.get("CHECKER_DECAL_DRY_RUN_OUT")
        msg = "expressions=%d domain=%s blend=%s" % (
            MEL.get_num_material_expressions(mat),
            mat.get_editor_property("material_domain"), mat.get_editor_property("blend_mode"))
        if out:
            with open(out, "w") as f:
                f.write(msg + "\n")
        unreal.log("SetupStartLineDecal: DRY_RUN OK " + msg)
        return
    place_decal(mi)
    unreal.log("SetupStartLineDecal: 完了。マス数・色は " + full(MI_NAME) + " で調整、レベルを保存してください")


main()
