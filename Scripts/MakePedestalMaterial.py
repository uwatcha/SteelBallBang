# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# 能力を乗せる台座 BP_OriginalPedestal を「黒いつやのある金属＋上面の縁に細く光るリング」にする UE の Python スクリプト
# （スレッド『台座のマテリアルを変える』2026-12-25）。テクスチャ・外部素材は使わない。
# 作るもの（/Game/Materials/Pedestal）:
#   M_PedestalLook          … 黒い金属のマテリアル。上を向いた面の、外周から RingInset cm 内側に、幅 RingWidth cm の光る円を描く
#                             （円の大きさは、そのメッシュの大きさから自動で決まる。上面の円盤 SM_Cylinder 用）
#   MI_PedestalBody         … 台座の本体（リングなし = RingIntensity 0）
#   MI_PedestalRing_Magnet  … 上面の円盤。青く光る（MF の台座）
#   MI_PedestalRing_Dash    … 上面の円盤。オレンジに光る（SB の台座）
# 付けるところ:
#   1. BP_OriginalPedestal の既定値（新しく置く台座用。円盤 = MI_PedestalRing_Magnet、ほか = MI_PedestalBody）
#   2. 開いているレベルに置いた台座。いちばん近い BallAbilityPickup の能力で、円盤の色（Magnet / Dash）を選ぶ
#      （レベルの台座には石の床のマテリアルが上書きされているので、上書きし直す）
# パラメータ（MI で調整。色を変えるときは MI_PedestalRing_* の RingColor）:
#   BaseColor / Metallic / Roughness … 金属の色・金属らしさ・つや（Roughness が小さいほどつやつや）
#   RoughnessVariation / NoiseScale  … つやのむら（ヘアラインのような細かいむら）の強さと細かさ
#   RingColor / RingIntensity        … リングの色と明るさ（Bloom で光って見える）
#   RingWidth / RingInset            … リングの幅と、外周からの距離 (cm)
#   PulseSpeed / PulseAmount         … リングがゆっくり明るくなったり暗くなったりする速さと強さ（0 で一定）
# 実行: エディタで Lvl_ThirdPerson を開き、「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。
#       マテリアルと BP は保存される。レベルの台座の変更は Cmd+Z で戻せる。よければ「ファイル」>「すべて保存」。
#       （テスト用: UnrealEditor-Cmd <uproject> -run=pythonscript -script="<このファイル> --dry-run" で保存せずに確かめる）
import math
import sys
import unreal

DRY_RUN = "--dry-run" in " ".join(sys.argv)

PATH = "/Game/Materials/Pedestal" if not DRY_RUN else "/Game/_ClaudeDryRun"
NAME = "M_PedestalLook"
FULL = PATH + "/" + NAME
BP_PATH = "/Game/Blueprints/Rooms/OriginalRoom/BP_OriginalPedestal"
RING_MESH = "SM_Cylinder"  # 上面の円盤のメッシュ名

# MI の名前 → 上書きするパラメータ
INSTANCES = {
    "MI_PedestalBody": {"RingIntensity": 0.0},
    "MI_PedestalRing_Magnet": {"RingColor": (0.1, 0.45, 1.0, 1.0)},
    "MI_PedestalRing_Dash": {"RingColor": (1.0, 0.35, 0.05, 1.0)},
}
# 能力（BallAbility の名前） → 円盤に付ける MI
RING_BY_ABILITY = {
    "MAGNETIC_FORCE": "MI_PedestalRing_Magnet",
    "SPEED_BOOSTER": "MI_PedestalRing_Dash",
}

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()

if EAL.does_asset_exist(FULL):
    mat = EAL.load_asset(FULL)
    MEL.delete_all_material_expressions(mat)
else:
    mat = TOOLS.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())


def E(cls, x, y):
    return MEL.create_material_expression(mat, cls, x, y)


def scalar(name, value, x, y, group="Pedestal"):
    e = E(unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    e.set_editor_property("group", group)
    return e


def vector(name, value, x, y, group="Pedestal"):
    e = E(unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(*value))
    e.set_editor_property("group", group)
    return e


def link(a, a_out, b, b_in):
    MEL.connect_material_expressions(a, a_out, b, b_in)


def op(cls, a, b, x, y):
    e = E(cls, x, y)
    link(a, "", e, "A")
    link(b, "", e, "B")
    return e


def mask(src, channels, x, y):
    e = E(unreal.MaterialExpressionComponentMask, x, y)
    for c in ("r", "g", "b", "a"):
        e.set_editor_property(c, c in channels)
    link(src, "", e, "")
    return e


# ----- パラメータ -----
base_color = vector("BaseColor", (0.3, 0.3, 0.33, 1.0), -600, -600, "Metal")
metallic = scalar("Metallic", 1.0, -600, -450, "Metal")
rough = scalar("Roughness", 0.3, -600, -350, "Metal")
rough_var = scalar("RoughnessVariation", 0.12, -1000, -250, "Metal")
noise_scale = vector("NoiseScale", (0.5, 0.02, 0.02, 0.0), -1800, -250, "Metal")
ring_color = vector("RingColor", (0.1, 0.45, 1.0, 1.0), -600, 300, "Ring")
ring_int = scalar("RingIntensity", 20.0, -600, 450, "Ring")
ring_width = scalar("RingWidth", 6.0, -2000, 450, "Ring")
ring_inset = scalar("RingInset", 15.0, -2000, 300, "Ring")
pulse_speed = scalar("PulseSpeed", 1.5, -1300, 700, "Ring")
pulse_amt = scalar("PulseAmount", 0.3, -1300, 850, "Ring")

# ----- つやのむら: Roughness + (noise - 0.5) * RoughnessVariation（ローカル座標なので、動かしても模様がずれない） -----
lp = E(unreal.MaterialExpressionLocalPosition, -1800, -400)
ns = mask(noise_scale, "rgb", -1600, -250)
npos = op(unreal.MaterialExpressionMultiply, lp, ns, -1400, -350)
noise = E(unreal.MaterialExpressionNoise, -1200, -350)
noise.set_editor_property("scale", 1.0)
noise.set_editor_property("levels", 2)
noise.set_editor_property("output_min", 0.0)
noise.set_editor_property("output_max", 1.0)
link(npos, "", noise, "Position")
ncent = E(unreal.MaterialExpressionSubtract, -950, -350)
ncent.set_editor_property("const_b", 0.5)
link(noise, "", ncent, "A")
rv = op(unreal.MaterialExpressionMultiply, ncent, rough_var, -800, -300)
radd = op(unreal.MaterialExpressionAdd, rough, rv, -450, -330)
rsat = E(unreal.MaterialExpressionSaturate, -300, -330)
link(radd, "", rsat, "")

# ----- リング: 上面で、中心からの距離 r が [R - Inset - Width, R - Inset] のところ -----
# R = メッシュの大きさ（ワールドの外接箱）の X の半分。r = ワールド位置 - メッシュの中心 の XY の長さ
wpos = E(unreal.MaterialExpressionWorldPosition, -2600, 0)
opos = E(unreal.MaterialExpressionObjectPositionWS, -2600, 120)
rel = op(unreal.MaterialExpressionSubtract, wpos, opos, -2400, 50)
rel_xy = mask(rel, "rg", -2250, 50)
dist = E(unreal.MaterialExpressionLength, -2100, 50)
link(rel_xy, "", dist, "")
bounds = E(unreal.MaterialExpressionObjectBounds, -2600, 250)
bx = mask(bounds, "r", -2400, 250)
radius = E(unreal.MaterialExpressionMultiply, -2250, 250)
radius.set_editor_property("const_b", 0.5)
link(bx, "", radius, "A")
outer = op(unreal.MaterialExpressionSubtract, radius, ring_inset, -1800, 250)  # リングの外側の半径
center_r = E(unreal.MaterialExpressionSubtract, -1600, 300)  # リングの中心の半径 = outer - Width/2
half_w = E(unreal.MaterialExpressionMultiply, -1800, 450)
half_w.set_editor_property("const_b", 0.5)
link(ring_width, "", half_w, "A")
link(outer, "", center_r, "A")
link(half_w, "", center_r, "B")
diff = op(unreal.MaterialExpressionSubtract, dist, center_r, -1400, 100)
adiff = E(unreal.MaterialExpressionAbs, -1250, 100)
link(diff, "", adiff, "")
# 1 - smoothstep(halfW - 1, halfW + 1, |r - center|)：縁を 2cm だけぼかす
lo = E(unreal.MaterialExpressionSubtract, -1250, 300)
lo.set_editor_property("const_b", 1.0)
link(half_w, "", lo, "A")
hi = E(unreal.MaterialExpressionAdd, -1250, 420)
hi.set_editor_property("const_b", 1.0)
link(half_w, "", hi, "A")
ss = E(unreal.MaterialExpressionSmoothStep, -1050, 200)
link(lo, "", ss, "Min")
link(hi, "", ss, "Max")
link(adiff, "", ss, "Value")
ring = E(unreal.MaterialExpressionOneMinus, -900, 200)
link(ss, "", ring, "")
# 上を向いた面だけ（法線の Z が 0.5〜0.9 でなめらかに切り替え）
vnorm = E(unreal.MaterialExpressionVertexNormalWS, -1250, 550)
nz = mask(vnorm, "b", -1100, 550)
up = E(unreal.MaterialExpressionSmoothStep, -950, 550)
up.set_editor_property("const_min", 0.5)
up.set_editor_property("const_max", 0.9)
link(nz, "", up, "Value")
ring_up = op(unreal.MaterialExpressionMultiply, ring, up, -750, 250)

# 明るさのゆらぎ: 1 + PulseAmount * sin(Time * PulseSpeed)
time = E(unreal.MaterialExpressionTime, -1300, 600)
tsp = op(unreal.MaterialExpressionMultiply, time, pulse_speed, -1100, 680)
sine = E(unreal.MaterialExpressionSine, -950, 680)
sine.set_editor_property("period", 2.0 * math.pi)
link(tsp, "", sine, "")
pa = op(unreal.MaterialExpressionMultiply, sine, pulse_amt, -800, 750)
pulse = E(unreal.MaterialExpressionAdd, -650, 750)
pulse.set_editor_property("const_a", 1.0)
link(pa, "", pulse, "B")

em1 = op(unreal.MaterialExpressionMultiply, ring_color, ring_int, -400, 350)
em2 = op(unreal.MaterialExpressionMultiply, em1, ring_up, -250, 300)
emissive = op(unreal.MaterialExpressionMultiply, em2, pulse, -100, 400)

MEL.connect_material_property(base_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(metallic, "", unreal.MaterialProperty.MP_METALLIC)
MEL.connect_material_property(rsat, "", unreal.MaterialProperty.MP_ROUGHNESS)
MEL.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(mat)

# ----- インスタンス -----
mis = {}
for mi_name, params in INSTANCES.items():
    mi_full = PATH + "/" + mi_name
    if EAL.does_asset_exist(mi_full):
        mi = EAL.load_asset(mi_full)
    else:
        mi = TOOLS.create_asset(mi_name, PATH, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, mat)
    MEL.clear_all_material_instance_parameters(mi)
    for key, value in params.items():
        if isinstance(value, tuple):
            MEL.set_material_instance_vector_parameter_value(mi, key, unreal.LinearColor(*value))
        else:
            MEL.set_material_instance_scalar_parameter_value(mi, key, value)
    MEL.update_material_instance(mi)
    mis[mi_name] = mi
    if not DRY_RUN:
        EAL.save_asset(mi_full)
if not DRY_RUN:
    EAL.save_asset(FULL)
unreal.log_warning("MakePedestalMaterial: マテリアル {} 個のノード、MI {} 個".format(
    MEL.get_num_material_expressions(mat), len(mis)))


def is_ring_mesh(comp):
    mesh = comp.get_editor_property("static_mesh")
    return mesh is not None and mesh.get_name() == RING_MESH


def set_all_slots(comp, mi):
    for i in range(comp.get_num_materials()):
        comp.set_material(i, mi)


# ----- 1. BP の既定値 -----
bp = EAL.load_asset(BP_PATH)
bp_count = 0
if bp:
    sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        obj = lib.get_associated_object(lib.get_data(h))
        if isinstance(obj, unreal.StaticMeshComponent):
            mi = mis["MI_PedestalRing_Magnet"] if is_ring_mesh(obj) else mis["MI_PedestalBody"]
            materials = [mi] * max(1, obj.get_num_materials())
            obj.set_editor_property("override_materials", materials)
            bp_count += 1
    if bp_count:
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        if not DRY_RUN:
            EAL.save_asset(BP_PATH)
unreal.log_warning("MakePedestalMaterial: BP のメッシュ {} 個に設定".format(bp_count))

# ----- 2. レベルに置いた台座 -----
if DRY_RUN:
    unreal.EditorLoadingAndSavingUtils.load_map("/Game/Maps/Lvl_ThirdPerson")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
pedestals = [a for a in actors if a.get_class().get_name() == "BP_OriginalPedestal_C"]
pickups = [a for a in actors if a.get_class().get_name().startswith("BallAbilityPickup")]
with unreal.ScopedEditorTransaction("台座のマテリアルを黒い金属にする"):
    for ped in pedestals:
        ring_name = "MI_PedestalRing_Magnet"
        if pickups:
            loc = ped.get_actor_location()
            near = min(pickups, key=lambda p: (p.get_actor_location() - loc).length())
            ability = str(near.get_editor_property("ability")).split(".")[-1].split(":")[0]
            ring_name = RING_BY_ABILITY.get(ability, ring_name)
            unreal.log_warning("MakePedestalMaterial: {} ← 近くの {}（{}）→ {}".format(
                ped.get_actor_label(), near.get_actor_label(), ability, ring_name))
        for comp in ped.get_components_by_class(unreal.StaticMeshComponent):
            comp.modify()
            set_all_slots(comp, mis[ring_name] if is_ring_mesh(comp) else mis["MI_PedestalBody"])
unreal.log_warning("MakePedestalMaterial: レベルの台座 {} 個に設定（よければ「すべて保存」）".format(len(pedestals)))
