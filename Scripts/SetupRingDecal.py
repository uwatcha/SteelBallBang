# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# 床にリングのデカールを貼るための UE の Python スクリプト（スレッド『床にリングのデカールを貼る』2026-12-05）。
# 輪は画像を使わず、マテリアルの中でデカールの中心からの距離で描く（太さ・大きさ・縁のぼかしをエディタで変えられる）。
#   1. デカール用マテリアル M_RingDecal を作る（Deferred Decal / Translucent）
#      パラメータ: Color（色）・Opacity（濃さ）・Emissive（光り方）・Radius（輪の外側の半径）・Thickness（太さ）・Softness（縁のぼかし）
#      Radius・Thickness・Softness は、デカールの半分の幅を 1 とした割合（Radius 1 でデカールの端まで）
#   2. マテリアル インスタンス MI_RingDecal を作る（数値はこちらで調整する）
#   3. ビューポートのカメラが見ている先の床に、デカール アクタ RingDecal を1つ置く（床の向きに合わせて投影）
# 実行: エディタの「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。
#       もう一度実行すると、1・2 は作り直し（MI の調整値は残す）、3 はデカールをもう1つ置く。
# 置いたあとはレベルを保存する（Ctrl+S / Cmd+S）。
import os
import unreal

FOLDER = "/Game/Textures/Decal"
MAT_NAME = "M_RingDecal"
MI_NAME = "MI_RingDecal"

DECAL_SIZE = unreal.Vector(32.0, 150.0, 150.0)  # X = 投影の深さ、Y・Z = リングの幅（cm）
TRACE_DISTANCE = 100000.0
FALLBACK_DISTANCE = 1000.0

# DRY_RUN = True のときは保存も配置もしない（コマンドレットでの試運転用）
DRY_RUN = os.environ.get("RING_DECAL_DRY_RUN") == "1"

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
            raise RuntimeError("SetupRingDecal: ノードをつなげませんでした: %s -> %s.%s" % (a.get_name(), b.get_name(), b_in))

    def scalar(name, value, x, y):
        e = E(unreal.MaterialExpressionScalarParameter, x, y)
        e.set_editor_property("parameter_name", name)
        e.set_editor_property("default_value", value)
        return e

    color = E(unreal.MaterialExpressionVectorParameter, -1400, -500)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    emissive = scalar("Emissive", 0.0, -1400, -300)
    opacity = scalar("Opacity", 1.0, -1400, 650)
    radius = scalar("Radius", 0.95, -1400, 200)
    thickness = scalar("Thickness", 0.15, -1400, 320)
    softness = scalar("Softness", 0.01, -1400, 440)

    # d = デカールの中心からの距離（中心 0、デカールの端 1）
    uv = E(unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    center = E(unreal.MaterialExpressionConstant2Vector, -1400, 80)
    center.set_editor_property("r", 0.5)
    center.set_editor_property("g", 0.5)
    dist = E(unreal.MaterialExpressionDistance, -1150, 20)
    link(uv, "", dist, "A")
    link(center, "", dist, "B")
    d = E(unreal.MaterialExpressionMultiply, -1000, 20)
    d.set_editor_property("const_b", 2.0)
    link(dist, "", d, "A")

    # 内側の半径 = Radius - Thickness、ぼかし幅は 0 にならないようにする
    inner = E(unreal.MaterialExpressionSubtract, -1150, 260)
    link(radius, "", inner, "A")
    link(thickness, "", inner, "B")
    min_soft = E(unreal.MaterialExpressionConstant, -1400, 540)
    min_soft.set_editor_property("r", 0.0001)
    soft = E(unreal.MaterialExpressionMax, -1150, 460)
    link(softness, "", soft, "A")
    link(min_soft, "", soft, "B")

    # 縁 = saturate((差) / Softness + 0.5) … 差が 0 の位置でちょうど半分の濃さ
    def edge(a, b, y):
        diff = E(unreal.MaterialExpressionSubtract, -850, y)
        link(a, "", diff, "A")
        link(b, "", diff, "B")
        div = E(unreal.MaterialExpressionDivide, -700, y)
        link(diff, "", div, "A")
        link(soft, "", div, "B")
        add = E(unreal.MaterialExpressionAdd, -550, y)
        add.set_editor_property("const_b", 0.5)
        link(div, "", add, "A")
        sat = E(unreal.MaterialExpressionSaturate, -400, y)
        link(add, "", sat, "")
        return sat

    outer_edge = edge(radius, d, 120)   # 外側の半径より内側で 1
    inner_edge = edge(d, inner, 320)    # 内側の半径より外側で 1
    ring = E(unreal.MaterialExpressionMultiply, -250, 220)
    link(outer_edge, "", ring, "A")
    link(inner_edge, "", ring, "B")
    alpha = E(unreal.MaterialExpressionMultiply, -100, 300)
    link(ring, "", alpha, "A")
    link(opacity, "", alpha, "B")

    # エミッシブ = Color × Emissive（0 なら光らない）
    emis = E(unreal.MaterialExpressionMultiply, -250, -400)
    link(color, "", emis, "A")
    link(emissive, "", emis, "B")

    for node, prop in ((color, unreal.MaterialProperty.MP_BASE_COLOR),
                       (emis, unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       (alpha, unreal.MaterialProperty.MP_OPACITY)):
        if not MEL.connect_material_property(node, "", prop):
            raise RuntimeError("SetupRingDecal: マテリアルの入力につなげませんでした: " + str(prop))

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
        unreal.log_warning("SetupRingDecal: ビューポートのカメラが取れないので、デカールは置きませんでした")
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
        unreal.log_warning("SetupRingDecal: カメラの先に床が無いので、カメラの前に置きました")

    # デカールはローカルの X 軸の向きへ投影する → 床の法線の逆向きに X を向ける（平らな床なら Pitch -90）
    rotation = unreal.MathLibrary.make_rot_from_x(normal * -1.0)

    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actor = eas.spawn_actor_from_class(unreal.DecalActor, location, rotation)
    actor.set_actor_label("RingDecal")
    decal = actor.get_component_by_class(unreal.DecalComponent)
    decal.set_decal_material(mi)
    decal.set_editor_property("decal_size", DECAL_SIZE)
    decal.set_editor_property("fade_screen_size", 0.0)
    eas.set_selected_level_actors([actor])
    unreal.log("SetupRingDecal: RingDecal を置きました: " + str(location))
    return actor


def main():
    mat = make_material()
    mi = make_instance(mat)
    if DRY_RUN:
        # 配置で使う API があるかだけ確かめる
        for name in ("UnrealEditorSubsystem", "EditorActorSubsystem", "DecalActor", "DecalComponent"):
            assert hasattr(unreal, name), name
        assert hasattr(unreal.DecalComponent, "set_decal_material")
        assert hasattr(unreal.MathLibrary, "make_rot_from_x")
        assert hasattr(unreal.SystemLibrary, "line_trace_single")
        out = os.environ.get("RING_DECAL_DRY_RUN_OUT")
        if out:
            with open(out, "w") as f:
                f.write("expressions=%d domain=%s blend=%s\n" % (
                    MEL.get_num_material_expressions(mat),
                    mat.get_editor_property("material_domain"), mat.get_editor_property("blend_mode")))
        unreal.log("SetupRingDecal: DRY_RUN OK domain=%s blend=%s" % (
            mat.get_editor_property("material_domain"), mat.get_editor_property("blend_mode")))
        return
    place_decal(mi)
    unreal.log("SetupRingDecal: 完了。色・濃さは " + full(MI_NAME) + " で調整、レベルを保存してください")


main()
