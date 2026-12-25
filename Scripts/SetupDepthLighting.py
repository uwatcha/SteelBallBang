# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# 箱と箱の前後関係を見やすくするため、太陽（DirectionalLight）を斜めに倒して、箱の影が下の段に落ちるようにする UE の Python スクリプト
# （スレッド『グレーの床を石の床に置き換える』2026-12-25）。
#   - 空の太陽として使っている DirectionalLight（なければ最初の1つ）の向きを SUN_PITCH / SUN_YAW にする（Roll はそのまま）
#   - 影を落とす設定（Cast Shadows）をオンにし、細かい段差にも影が付くよう Contact Shadow Length を CONTACT_SHADOW_LENGTH にする
#   変える前の値はアウトプットログに出す。1回の操作なので Cmd+Z で戻せる。
#   ゴールの夜の演出（ABallGoal）は、ゲーム開始時の太陽の向きから夜へ動かすので、ここで向きを変えてもそのまま動く。
# 実行: Lvl_ThirdPerson を開き、「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。よければレベルを保存する。
#       角度を変えたいときは、レベルの DirectionalLight を選んで回転を直接いじってよい（下の値は最初の目安）。
# テスト用: 環境変数 DEPTH_LIGHT_DRY_RUN=1 なら、見つけたライトと今の値を出すだけで何も変えない。
import os
import unreal

SUN_PITCH = -40.0             # 下向きの角度。-90 で真上から（影が真下に落ちて段差が見えにくい）、0 に近いほど影が長い
SUN_YAW = 35.0                # 影の落ちる方向
CONTACT_SHADOW_LENGTH = 0.1   # 画面の大きさに対する割合。0 で無効

DRY_RUN = os.environ.get("DEPTH_LIGHT_DRY_RUN") == "1"


def find_sun(actors):
    lights = [a for a in actors if isinstance(a, unreal.DirectionalLight)]
    for a in lights:
        comp = a.get_component_by_class(unreal.DirectionalLightComponent)
        if comp and comp.get_editor_property("atmosphere_sun_light"):
            return a, comp
    if lights:
        return lights[0], lights[0].get_component_by_class(unreal.DirectionalLightComponent)
    return None, None


def main():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    sun, comp = find_sun(actors)
    if sun is None:
        unreal.log_error("DirectionalLight が見つかりません")
        return

    rot = sun.get_actor_rotation()
    unreal.log("太陽: {}  変える前: Pitch {:.1f} / Yaw {:.1f} / Roll {:.1f}、Cast Shadows {}、Contact Shadow Length {}、Mobility {}".format(
        sun.get_actor_label(), rot.pitch, rot.yaw, rot.roll,
        comp.get_editor_property("cast_shadows"), comp.get_editor_property("contact_shadow_length"),
        comp.get_editor_property("mobility")))
    if DRY_RUN:
        return

    with unreal.ScopedEditorTransaction("太陽を斜めにして影を落とす"):
        sun.modify()
        comp.modify()
        sun.set_actor_rotation(unreal.Rotator(roll=rot.roll, pitch=SUN_PITCH, yaw=SUN_YAW), False)
        comp.set_editor_property("cast_shadows", True)
        comp.set_editor_property("contact_shadow_length", CONTACT_SHADOW_LENGTH)

    unreal.log("太陽を Pitch {} / Yaw {} にしました".format(SUN_PITCH, SUN_YAW))
    if comp.get_editor_property("mobility") != unreal.ComponentMobility.MOVABLE:
        unreal.log_warning("太陽の Mobility が Movable ではありません。影を見るにはライティングのビルドが要ります（ゴールの夜の演出も動きません）")


main()
