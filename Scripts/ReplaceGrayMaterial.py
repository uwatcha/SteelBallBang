# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# 開いているレベルの中で MI_PrototypeGrid_Gray を使っているところを、別のマテリアルに置き換える UE の Python スクリプト
# （スレッド『グレーの床を石の床に置き換える』2026-12-25）。
# 置き換える場所:
#   1. アクター・コンポーネントのマテリアルのプロパティ（ABallRoom などの BaseMaterial / LookMaterial など）
#      → 変えるとコンストラクションが走り直し、部屋の床・壁などが新しいマテリアルで作り直される
#   2. メッシュのマテリアルのスロット（スタティックメッシュ・ブーリアンで作ったメッシュなど）
#      → レベルに置いたものだけを上書きする。メッシュのアセット自体は変えない
# 実行: エディタで置き換えたいレベルを開き、「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。
#       結果は「アウトプットログ」に出る。まとめて1回の操作なので、Cmd+Z で元に戻せる。
#       よければレベルを保存する（「ファイル」>「すべて保存」）。
# 試すだけ: 環境変数 REPLACE_GRAY_DRY_RUN=1 なら、数えるだけで何も変えない。
import os
import unreal

OLD_PATH = "/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray.MI_PrototypeGrid_Gray"
NEW_PATH = "/Game/Fab/Megascans/3D/Roman_Stone_Floor_tkkrcayfa/High/tkkrcayfa_tier_1/Materials/MI_tkkrcayfa.MI_tkkrcayfa"

# C++ のアクター・コンポーネントが持つマテリアルのプロパティ（Python では snake_case）
MATERIAL_PROPERTIES = [
    "base_material", "look_material", "metal_material", "frame_material_override",
    "rail_material", "lightning_material", "shell_material", "icon_material",
    "flag_base_material", "cannon_base_material", "checker_material",
    "falling_tile_material", "field_material", "line_material", "material",
]

DRY_RUN = os.environ.get("REPLACE_GRAY_DRY_RUN") == "1"


def same_material(mat, old_mat):
    return mat is not None and mat.get_path_name() == old_mat.get_path_name()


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


def main():
    old_mat = unreal.load_asset(OLD_PATH)
    new_mat = unreal.load_asset(NEW_PATH)
    if old_mat is None or new_mat is None:
        unreal.log_error("マテリアルが読み込めません: {} / {}".format(OLD_PATH if old_mat is None else "", NEW_PATH if new_mat is None else ""))
        return

    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    log = []
    prop_count = 0
    slot_count = 0
    touched = set()

    with unreal.ScopedEditorTransaction("MI_PrototypeGrid_Gray を置き換え"):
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
