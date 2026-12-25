# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# 開いているレベルの中で MI_PrototypeGrid_Gray・MI_ThirdPersonColWay（と前に使った Fab の石の床）を使っているところを、ワールド座標で貼る石の床 MI_StoneFloor_World に置き換える UE の Python スクリプト
# （先に Scripts/MakeWorldAlignedMaterial.py を実行して MI を作っておく）
# （スレッド『グレーの床を石の床に置き換える』2026-12-25）。
# 置き換える場所:
#   1. アクター・コンポーネントのマテリアルのプロパティ（ABallRoom などの BaseMaterial / LookMaterial など）
#      → 変えるとコンストラクションが走り直し、部屋の床・壁などが新しいマテリアルで作り直される
#   2. メッシュのマテリアルのスロット（スタティックメッシュ・ブーリアンで作ったメッシュなど）
#      → レベルに置いたものだけを上書きする。メッシュのアセット自体は変えない
# 置き換える前に、置き換え先のマテリアルを調べる（親・テクスチャが空でないか・参照先がディスクに保存されているか）。
#       問題があればアウトプットログに赤字で出し、何も変えずに止まる。
# 実行: エディタで置き換えたいレベルを開き、「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。
#       結果は「アウトプットログ」に出る。まとめて1回の操作なので、Cmd+Z で元に戻せる。
#       よければレベルを保存する（「ファイル」>「すべて保存」）。
# 試すだけ: 環境変数 REPLACE_GRAY_DRY_RUN=1 なら、数えるだけで何も変えない。
import os
import unreal

# 置き換える元。前に Fab の石の床（High / Medium）で置き換えたところも、置き換え直す
OLD_PATHS = [
    "/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray.MI_PrototypeGrid_Gray",
    "/Game/Materials/MI_ThirdPersonColWay.MI_ThirdPersonColWay",
    "/Game/Fab/Megascans/3D/Roman_Stone_Floor_tkkrcayfa/High/tkkrcayfa_tier_1/Materials/MI_tkkrcayfa.MI_tkkrcayfa",
    "/Game/Fab/Megascans/3D/Roman_Stone_Floor_tkkrcayfa/Medium/tkkrcayfa_tier_2/Materials/MI_tkkrcayfa.MI_tkkrcayfa",
]
# ワールド座標で貼る石の床（Scripts/MakeWorldAlignedMaterial.py で作る）。アクタの大きさに関係なく石の大きさがそろう
NEW_PATH = "/Game/Materials/WorldAligned/MI_StoneFloor_World.MI_StoneFloor_World"

# C++ のアクター・コンポーネントが持つマテリアルのプロパティ（Python では snake_case）
MATERIAL_PROPERTIES = [
    "base_material", "look_material", "metal_material", "frame_material_override",
    "rail_material", "lightning_material", "shell_material", "icon_material",
    "flag_base_material", "cannon_base_material", "checker_material",
    "falling_tile_material", "field_material", "line_material", "material",
]

DRY_RUN = os.environ.get("REPLACE_GRAY_DRY_RUN") == "1"


def same_material(mat, old_mats):
    return mat is not None and mat.get_path_name() in old_mats


def replace_properties(obj, old_mat, new_mat, log):
    count = 0
    for prop in MATERIAL_PROPERTIES:
        try:
            value = obj.get_editor_property(prop)
        except Exception:
            continue
        if isinstance(value, unreal.MaterialInterface) and same_material(value, old_mat):
            if not DRY_RUN:
                obj.modify()
                obj.set_editor_property(prop, new_mat)
            log.append("  プロパティ {} . {}".format(obj.get_name(), prop))
            count += 1
    return count


def replace_slots(actor, old_mat, new_mat, log):
    count = 0
    leftover_mid = 0
    for comp in actor.get_components_by_class(unreal.MeshComponent):
        for i in range(comp.get_num_materials()):
            mat = comp.get_material(i)
            if same_material(mat, old_mat):
                if not DRY_RUN:
                    comp.modify()
                    comp.set_material(i, new_mat)
                log.append("  スロット {} . {} [{}]".format(actor.get_actor_label(), comp.get_name(), i))
                count += 1
            elif isinstance(mat, unreal.MaterialInstanceDynamic) and same_material(mat.get_editor_property("parent"), old_mat):
                # 実行中に作られる色付きのマテリアル。元のプロパティを変えれば作り直されるので、ここでは数えるだけ
                leftover_mid += 1
    return count, leftover_mid


def check_material(mat):
    """置き換え先のマテリアルに問題がないか調べ、問題の説明のリストを返す（空なら問題なし）。
    Fab から追加して保存しないままだと、MI だけがあってテクスチャが無く、真っ白になる。それを見つける。"""
    problems = []
    # 1. 親マテリアルがあるか
    if isinstance(mat, unreal.MaterialInstance) and mat.get_editor_property("parent") is None:
        problems.append("親マテリアルがありません")
    # 2. テクスチャのパラメータが空になっていないか
    if isinstance(mat, unreal.MaterialInstance):
        for name in unreal.MaterialEditingLibrary.get_texture_parameter_names(mat):
            tex = unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(mat, name)
            if tex is None:
                problems.append("テクスチャのパラメータ {} が空です".format(name))
    # 3. 参照しているアセット（テクスチャ・親マテリアル）がディスクにあるか
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    package = mat.get_outermost().get_name()
    options = unreal.AssetRegistryDependencyOptions(include_soft_package_references=False,
                                                     include_hard_package_references=True)
    for dep in registry.get_dependencies(package, options) or []:
        dep = str(dep)
        if dep.startswith("/Script/"):
            continue
        if not unreal.EditorAssetLibrary.does_asset_exist(dep):
            problems.append("参照しているアセットがありません: " + dep)
            continue
        # 読み込んであってもディスクに保存されていない（Fab から追加して未保存）ものを見つける
        if dep.startswith("/Game/") and not unreal.Paths.file_exists(
                unreal.Paths.convert_relative_path_to_full(
                    unreal.Paths.project_content_dir() + dep[len("/Game/"):] + ".uasset")):
            problems.append("参照しているアセットが保存されていません（「すべて保存」が必要）: " + dep)
    return problems


def main():
    new_mat = unreal.load_asset(NEW_PATH)
    if new_mat is None:
        unreal.log_error("置き換え先のマテリアルが読み込めません: " + NEW_PATH)
        return
    problems = check_material(new_mat)
    if problems:
        for p in problems:
            unreal.log_error("置き換え先のマテリアルの問題: " + p)
        unreal.log_error("問題があるので置き換えを中止しました（何も変えていません）: " + NEW_PATH)
        return
    unreal.log("置き換え先のマテリアルのチェック: 問題なし")
    # 元のマテリアルはパス名で比べる（消したアセットを読み込まずに済む）
    old_mat = set(OLD_PATHS)

    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    log = []
    prop_count = 0
    slot_count = 0
    touched = set()

    with unreal.ScopedEditorTransaction("グレーの床を石の床に置き換え"):
        # 1. 先にプロパティ（コンストラクションが走り直すので、スロットはそのあとで見る）
        for actor in actors:
            n = replace_properties(actor, old_mat, new_mat, log)
            for comp in actor.get_components_by_class(unreal.ActorComponent):
                n += replace_properties(comp, old_mat, new_mat, log)
            if n:
                touched.add(actor.get_actor_label())
            prop_count += n

        # 2. メッシュのスロット（コンストラクションで作り直されたあとの状態を見るため、取り直す）
        leftover_total = 0
        for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
            n, leftover = replace_slots(actor, old_mat, new_mat, log)
            if n:
                touched.add(actor.get_actor_label())
            slot_count += n
            leftover_total += leftover

    for line in log:
        unreal.log(line)
    head = "（試すだけ・変更なし）" if DRY_RUN else ""
    unreal.log("{}置き換え: アクター {} 個、プロパティ {} か所、スロット {} か所（調べたアクター {} 個）".format(
        head, len(touched), prop_count, slot_count, len(actors)))
    if leftover_total:
        unreal.log_warning("グレーを元にした色付きマテリアルが {} か所残っています。"
                           "該当アクターを少し動かして戻すと作り直されます。".format(leftover_total))


main()
