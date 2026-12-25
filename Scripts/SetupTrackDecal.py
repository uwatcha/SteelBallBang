# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# 床に貼るレース場のトラック（コンクリート＋中央の白い点線）のデカールを作る UE の Python スクリプト
# （スレッド『レース場のトラックのデカールを作る』2026-12-25）。
# 画像は使わず、マテリアルの中で描く（SetupStartLineDecal.py と同じやり方）。
#   1. デカール用マテリアル M_TrackDecal を作る（Deferred Decal / Translucent）
#      コンクリート: ワールド座標のノイズでまだら模様と細かい粒を作る（デカールを伸ばしても模様は伸びない）
#      点線: デカールの長さ方向に、DashLength cm の線と GapLength cm のすき間をくり返す
#   2. マテリアル インスタンス MI_Track を作る（色・点線の長さなどはこちらで調整する）
#      TrackLength / TrackWidth は「デカールの大きさ (cm)」。デカールの Decal Size を変えたら、ここも合わせる
#      （合わせないと点線の長さ・太さが cm どおりにならない。模様がずれるだけで壊れはしない）
#   3. ビューポートのカメラが見ている先の床に、デカール アクタ Track を1つ置く
# 実行: エディタの「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。
#       もう一度実行すると、1・2 は作り直し（MI の調整値は残す）、3 はデカールをもう1つ置く。
# 置いたあとはレベルを保存する（Cmd+S）。
# テスト用: 環境変数 TRACK_DECAL_DRY_RUN=1 で UnrealEditor-Cmd -run=pythonscript から実行すると、保存も配置もしない。
import os
import unreal

FOLDER = "/Game/Textures/Decal"
MAT_NAME = "M_TrackDecal"
MI_NAME = "MI_Track"

TRACK_LENGTH = 2000.0   # 置くときの長さ（cm）
TRACK_WIDTH = 400.0     # 置くときの幅（cm）
DECAL_DEPTH = 32.0      # 投影の深さ（cm）
TRACE_DISTANCE = 100000.0
FALLBACK_DISTANCE = 1000.0

DRY_RUN = os.environ.get("TRACK_DECAL_DRY_RUN") == "1"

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

    def link(a, b, b_in=""):
        if not MEL.connect_material_expressions(a, "", b, b_in):
            raise RuntimeError("SetupTrackDecal: ノードをつなげませんでした: %s -> %s.%s" % (a.get_name(), b.get_name(), b_in))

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

    def const(value, x, y):
        e = E(unreal.MaterialExpressionConstant, x, y)
        e.set_editor_property("r", value)
        return e

    def op(cls, a, b, x, y):
        e = E(cls, x, y)
        link(a, e, "A")
        link(b, e, "B")
        return e

    def one_in(cls, a, x, y):
        e = E(cls, x, y)
        link(a, e, "")
        return e

    def mask(src, channel, x, y):
        e = E(unreal.MaterialExpressionComponentMask, x, y)
        for c in ("r", "g", "b", "a"):
            e.set_editor_property(c, c == channel)
        link(src, e, "")
        return e

    def noise(position, levels, x, y):
        e = E(unreal.MaterialExpressionNoise, x, y)
        e.set_editor_property("scale", 1.0)
        e.set_editor_property("levels", levels)
        e.set_editor_property("output_min", 0.0)
        e.set_editor_property("output_max", 1.0)
        link(position, e, "")  # 1つ目の入力 = Position
        return e

    # 線の縁をくっきりさせる係数（cm の差に掛けて 0〜1 に丸める）
    sharp = const(50.0, -1800, 700)

    # --- 点線 ---
    # デカールの UV は U = 長さ方向（ローカル Z）、V = 幅方向（ローカル Y）
    uv = E(unreal.MaterialExpressionTextureCoordinate, -1800, 300)
    u = mask(uv, "r", -1600, 260)
    v = mask(uv, "g", -1600, 420)
    length = scalar("TrackLength", TRACK_LENGTH, -1600, 340)
    width = scalar("TrackWidth", TRACK_WIDTH, -1600, 500)
    along = op(unreal.MaterialExpressionMultiply, u, length, -1400, 280)           # 長さ方向の位置 (cm)
    half = const(0.5, -1600, 580)
    v_center = op(unreal.MaterialExpressionSubtract, v, half, -1400, 420)
    across = one_in(unreal.MaterialExpressionAbs,
                    op(unreal.MaterialExpressionMultiply, v_center, width, -1250, 440), -1100, 440)  # 中央からの距離 (cm)

    dash_len = scalar("DashLength", 300.0, -1400, 120)
    gap_len = scalar("GapLength", 300.0, -1400, 200)
    dash_offset = scalar("DashOffset", 0.0, -1250, 120)
    period = op(unreal.MaterialExpressionAdd, dash_len, gap_len, -1250, 200)
    along_off = op(unreal.MaterialExpressionAdd, along, dash_offset, -1100, 280)
    phase = op(unreal.MaterialExpressionFmod, along_off, period, -950, 240)       # 1周期の中での位置
    dash = one_in(unreal.MaterialExpressionSaturate,
                  op(unreal.MaterialExpressionMultiply,
                     op(unreal.MaterialExpressionSubtract, dash_len, phase, -800, 200), sharp, -650, 220),
                  -500, 220)                                                       # 線の部分 = 1

    line_width = scalar("LineWidth", 20.0, -1250, 560)
    line_half = op(unreal.MaterialExpressionMultiply, line_width, half, -1100, 560)
    line = one_in(unreal.MaterialExpressionSaturate,
                  op(unreal.MaterialExpressionMultiply,
                     op(unreal.MaterialExpressionSubtract, line_half, across, -950, 500), sharp, -800, 500),
                  -650, 500)                                                       # 中央の帯 = 1
    line_opacity = scalar("LineOpacity", 1.0, -650, 600)
    line_mask = op(unreal.MaterialExpressionMultiply,
                   op(unreal.MaterialExpressionMultiply, dash, line, -400, 360), line_opacity, -250, 400)

    # --- コンクリート ---
    wp = E(unreal.MaterialExpressionWorldPosition, -1800, -500)
    blotch_scale = scalar("BlotchScale", 0.004, -1800, -400)    # まだら模様の細かさ（1/cm）
    grain_scale = scalar("GrainScale", 0.15, -1800, -250)       # 粒の細かさ（1/cm）
    blotch = noise(op(unreal.MaterialExpressionMultiply, wp, blotch_scale, -1600, -450), 4, -1400, -450)
    grain = noise(op(unreal.MaterialExpressionMultiply, wp, grain_scale, -1600, -300), 2, -1400, -300)

    concrete_dark = vector("ConcreteDark", unreal.LinearColor(0.16, 0.16, 0.155, 1.0), -1200, -650)
    concrete_light = vector("ConcreteLight", unreal.LinearColor(0.30, 0.30, 0.29, 1.0), -1200, -500)
    concrete = E(unreal.MaterialExpressionLinearInterpolate, -1000, -550)
    link(concrete_dark, concrete, "A")
    link(concrete_light, concrete, "B")
    link(blotch, concrete, "Alpha")

    grain_strength = scalar("GrainStrength", 0.25, -1200, -200)   # 粒の濃さ（0 で粒なし）
    one = const(1.0, -1200, -120)
    grain_dark = op(unreal.MaterialExpressionSubtract, one, grain_strength, -1000, -180)
    grain_mul = E(unreal.MaterialExpressionLinearInterpolate, -850, -250)
    link(grain_dark, grain_mul, "A")
    link(one, grain_mul, "B")
    link(grain, grain_mul, "Alpha")
    concrete_final = op(unreal.MaterialExpressionMultiply, concrete, grain_mul, -700, -400)

    # --- 合成 ---
    line_color = vector("LineColor", unreal.LinearColor(0.85, 0.85, 0.85, 1.0), -400, -150)
    base = E(unreal.MaterialExpressionLinearInterpolate, -150, -300)
    link(concrete_final, base, "A")
    link(line_color, base, "B")
    link(line_mask, base, "Alpha")

    concrete_rough = scalar("ConcreteRoughness", 0.9, -400, 0)
    line_rough = scalar("LineRoughness", 0.6, -400, 80)
    rough = E(unreal.MaterialExpressionLinearInterpolate, -150, 20)
    link(concrete_rough, rough, "A")
    link(line_rough, rough, "B")
    link(line_mask, rough, "Alpha")

    opacity = scalar("Opacity", 1.0, -150, 200)   # 下の床の透け具合（1 で完全にコンクリート）

    for node, prop in ((base, unreal.MaterialProperty.MP_BASE_COLOR),
                       (rough, unreal.MaterialProperty.MP_ROUGHNESS),
                       (opacity, unreal.MaterialProperty.MP_OPACITY)):
        if not MEL.connect_material_property(node, "", prop):
            raise RuntimeError("SetupTrackDecal: マテリアルの入力につなげませんでした: " + str(prop))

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
        unreal.log_warning("SetupTrackDecal: ビューポートのカメラが取れないので、デカールは置きませんでした")
        return None
    cam_loc, cam_rot = cam
    forward = cam_rot.get_forward_vector()
    hit = unreal.SystemLibrary.line_trace_single(
        world, cam_loc, cam_loc + forward * TRACE_DISTANCE, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [],
        unreal.DrawDebugTrace.NONE, True)
    if hit:
        t = hit.to_tuple()
        location = t[5]          # impact_point
        normal = t[7]            # impact_normal
    else:
        location = cam_loc + forward * FALLBACK_DISTANCE
        normal = unreal.Vector(0.0, 0.0, 1.0)
        unreal.log_warning("SetupTrackDecal: カメラの先に床が無いので、カメラの前に置きました")

    # デカールはローカルの X 軸の向きへ投影する → 床の法線の逆向きに X を向ける（平らな床なら Pitch -90）
    rotation = unreal.MathLibrary.make_rot_from_x(normal * -1.0)

    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actor = eas.spawn_actor_from_class(unreal.DecalActor, location, rotation)
    actor.set_actor_label("Track")
    decal = actor.get_component_by_class(unreal.DecalComponent)
    decal.set_decal_material(mi)
    # DecalSize は半分の大きさ（box extent）。Z が長さ（点線の向き）、Y が幅、X が投影の深さ
    decal.set_editor_property("decal_size", unreal.Vector(DECAL_DEPTH * 0.5, TRACK_WIDTH * 0.5, TRACK_LENGTH * 0.5))
    decal.set_editor_property("fade_screen_size", 0.0)
    eas.set_selected_level_actors([actor])
    unreal.log("SetupTrackDecal: Track を置きました: " + str(location))
    return actor


def main():
    mat = make_material()
    mi = make_instance(mat)
    if DRY_RUN:
        msg = "expressions=%d domain=%s blend=%s" % (
            MEL.get_num_material_expressions(mat),
            mat.get_editor_property("material_domain"), mat.get_editor_property("blend_mode"))
        out = os.environ.get("TRACK_DECAL_DRY_RUN_OUT")
        if out:
            with open(out, "w") as f:
                f.write(msg + "\n")
        unreal.log("SetupTrackDecal: DRY_RUN OK " + msg)
        return
    place_decal(mi)
    unreal.log("SetupTrackDecal: 完了。色・点線は " + full(MI_NAME) + " で調整、レベルを保存してください")


main()
