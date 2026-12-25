# Author: Claude（ファイル全体を Claude が実装。README.md「実装者の記録」参照）
# 箱どうしの面がぴったり重なってチカチカする（Zファイティング）ところを探し、直せるものは直す UE の Python スクリプト
# （スレッド『グレーの床を石の床に置き換える』2026-12-25）。
# 見つけ方:
#   1. レベルの箱のメッシュ（BOX_MESHES。部屋 BallRoom の床・壁の箱＝インスタンスも含む）を集め、ワールドでの6つの面を出す
#   2. 2つの箱の組み合わせを総当たりで調べ、「同じ向きの面」「面の位置の差が PLANE_TOLERANCE 未満」
#      「面どうしが MIN_OVERLAP 以上の広さで重なる」がそろったものを重なりとする
#      （向かい合わせにくっついた面は、ちらつかないので除く）
#   下面どうしは、ふつう見えないので数えない（IGNORE_BOTTOM）
#   調べないもの: 箱でないメッシュ（円柱・坂・ブーリアンで作ったメッシュ・穴のある床など）、90°の倍数でない角度に回した箱
# 直し方（ダイアログで「はい」を選んだときだけ）:
#   レベルに直接置いた箱（StaticMeshActor）を、重なった面から FIX_OFFSET cm 引っ込める（箱ごと動かす）。
#   同じ箱の両側の面（+X 面と -X 面など）が重なるときは、動かさずにその向きだけ両側から縮める。
#   両方とも直せるときは、重なった面が小さいほうを動かす。部屋など C++ が組み立てる箱は動かさず、一覧に出すだけ。
#   1回の操作なので Cmd+Z で一度に戻せる。よければレベルを保存する。
# 実行: Lvl_ThirdPerson を開き、「ツール」>「Python スクリプトを実行...」でこのファイルを選ぶ。
#       一覧はアウトプットログに出て、重なりのあるアクタが選択された状態になる。
# テスト用: 環境変数 ZFIGHT_DRY_RUN=1 なら、ダイアログを出さず、何も変えない（コマンドレット用）。
import os
import unreal

BOX_MESHES = {
    "/Engine/BasicShapes/Cube.Cube",
    "/Game/LevelPrototyping/Meshes/SM_Cube.SM_Cube",
}
PLANE_TOLERANCE = 0.1   # cm。面の位置の差がこれ未満なら「同じ位置」
MIN_OVERLAP = 1.0       # cm。重なりの縦・横がどちらもこれ以上なら数える
FIX_OFFSET = 0.2        # cm。直すときに引っ込める量
ANGLE_TOLERANCE = 0.01  # 度。回転が 90° の倍数かどうかの許容
IGNORE_BOTTOM = True    # 下面どうしの重なりは数えない（カメラは上から見るので、ふつうは見えない）

DRY_RUN = os.environ.get("ZFIGHT_DRY_RUN") == "1"

AXIS_NAMES = ["X", "Y", "Z"]
FACE_NAMES = {(0, 1): "+X 面", (0, -1): "-X 面", (1, 1): "+Y 面", (1, -1): "-Y 面", (2, 1): "上面", (2, -1): "下面"}


class Box:
    def __init__(self, actor, comp, instance, bmin, bmax):
        self.actor = actor
        self.comp = comp
        self.instance = instance   # ISM のインスタンス番号。ふつうのメッシュは -1
        self.min = bmin
        self.max = bmax
        # 直せるのは、レベルに直接置いた StaticMeshActor の本体のメッシュだけ
        self.fixable = (instance < 0 and isinstance(actor, unreal.StaticMeshActor)
                        and comp == actor.get_editor_property("static_mesh_component"))

    def label(self):
        name = self.actor.get_actor_label()
        if self.instance >= 0:
            name += " ({} #{})".format(self.comp.get_name(), self.instance)
        return name

    def face_area(self, axis):
        a, b = [i for i in range(3) if i != axis]
        return (self.max[a] - self.min[a]) * (self.max[b] - self.min[b])


def is_right_angle(rotator):
    for v in (rotator.roll, rotator.pitch, rotator.yaw):
        r = abs(v) % 90.0
        if min(r, 90.0 - r) > ANGLE_TOLERANCE:
            return False
    return True


def world_bounds(local_box, transform):
    lo, hi = local_box.min, local_box.max
    xs, ys, zs = [], [], []
    for x in (lo.x, hi.x):
        for y in (lo.y, hi.y):
            for z in (lo.z, hi.z):
                p = transform.transform_location(unreal.Vector(x, y, z))
                xs.append(p.x)
                ys.append(p.y)
                zs.append(p.z)
    return [min(xs), min(ys), min(zs)], [max(xs), max(ys), max(zs)]


def collect_boxes(actors):
    boxes = []
    skipped = 0
    for actor in actors:
        for comp in actor.get_components_by_class(unreal.StaticMeshComponent):
            if not comp.is_visible():
                continue
            mesh = comp.get_editor_property("static_mesh")
            if mesh is None:
                continue
            if mesh.get_path_name() not in BOX_MESHES:
                skipped += 1
                continue
            local_box = mesh.get_bounding_box()
            if isinstance(comp, unreal.InstancedStaticMeshComponent):
                for i in range(comp.get_instance_count()):
                    t = comp.get_instance_transform(i, True)
                    if not is_right_angle(t.rotation.rotator()):
                        skipped += 1
                        continue
                    bmin, bmax = world_bounds(local_box, t)
                    boxes.append(Box(actor, comp, i, bmin, bmax))
            else:
                t = comp.get_world_transform()
                if not is_right_angle(t.rotation.rotator()):
                    skipped += 1
                    continue
                bmin, bmax = world_bounds(local_box, t)
                boxes.append(Box(actor, comp, -1, bmin, bmax))
        # 箱でない形（穴のある床の DynamicMesh など）も数だけ出す
        skipped += len(actor.get_components_by_class(unreal.DynamicMeshComponent))
    return boxes, skipped


def find_overlaps(boxes):
    results = []
    tol = PLANE_TOLERANCE
    for i in range(len(boxes)):
        a = boxes[i]
        for j in range(i + 1, len(boxes)):
            b = boxes[j]
            # 箱どうしが離れていれば調べない
            if any(a.max[k] < b.min[k] - tol or b.max[k] < a.min[k] - tol for k in range(3)):
                continue
            for axis in range(3):
                o1, o2 = [k for k in range(3) if k != axis]
                w1 = min(a.max[o1], b.max[o1]) - max(a.min[o1], b.min[o1])
                w2 = min(a.max[o2], b.max[o2]) - max(a.min[o2], b.min[o2])
                if w1 < MIN_OVERLAP or w2 < MIN_OVERLAP:
                    continue
                for sign in (1, -1):
                    if IGNORE_BOTTOM and axis == 2 and sign < 0:
                        continue
                    pa = a.max[axis] if sign > 0 else a.min[axis]
                    pb = b.max[axis] if sign > 0 else b.min[axis]
                    if abs(pa - pb) < tol:
                        results.append((a, b, axis, sign, w1, w2))
    return results


def plan_fixes(overlaps):
    """動かす箱と向きを決める。sign は面の外向き（+1 / -1）。
    同じ箱の同じ軸の両側（+X 面と -X 面など）が重なるときは sign = 0 とし、動かさずにその軸だけ縮める"""
    moves = {}      # (actor のパス, axis) -> (box, sign)
    unfixable = []
    for a, b, axis, sign, w1, w2 in overlaps:
        cands = [x for x in (a, b) if x.fixable]
        if not cands:
            unfixable.append((a, b, axis, sign, w1, w2))
            continue
        target = min(cands, key=lambda x: x.face_area(axis))
        key = (target.actor.get_path_name(), axis)
        if key in moves and moves[key][1] != sign:
            sign = 0
        moves[key] = (target, sign)
    return moves, unfixable


def shrink_axis(actor, axis, amount):
    """ワールドの軸 axis の向きに、両側から amount cm ずつ縮める（中心の位置は変えない）"""
    comp = actor.get_editor_property("static_mesh_component")
    mesh = comp.get_editor_property("static_mesh")
    t = actor.get_actor_transform()
    old_min, old_max = world_bounds(mesh.get_bounding_box(), t)
    size = old_max[axis] - old_min[axis]
    if size <= amount * 4:
        return False
    # ワールドの軸 axis を向いている、ローカルの軸を探す（回転は 90° の倍数なので、どれか1つ）
    world_dir = [unreal.Vector(1, 0, 0), unreal.Vector(0, 1, 0), unreal.Vector(0, 0, 1)][axis]
    local_axes = [t.rotation.get_axis_x(), t.rotation.get_axis_y(), t.rotation.get_axis_z()]
    k = max(range(3), key=lambda i: abs(local_axes[i].dot(world_dir)))
    scale = actor.get_actor_scale3d()
    values = [scale.x, scale.y, scale.z]
    values[k] *= (size - amount * 2) / size
    actor.set_actor_scale3d(unreal.Vector(values[0], values[1], values[2]))
    # 原点が箱の中心でないメッシュもあるので、縮めたあと中心を元の位置へ戻す
    new_min, new_max = world_bounds(mesh.get_bounding_box(), actor.get_actor_transform())
    d = [((old_min[i] + old_max[i]) - (new_min[i] + new_max[i])) * 0.5 for i in range(3)]
    loc = actor.get_actor_location()
    actor.set_actor_location(unreal.Vector(loc.x + d[0], loc.y + d[1], loc.z + d[2]), False, False)
    return True


def main():
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actors = actor_subsystem.get_all_level_actors()
    boxes, skipped = collect_boxes(actors)
    overlaps = find_overlaps(boxes)

    for a, b, axis, sign, w1, w2 in overlaps:
        mark = "直せる" if (a.fixable or b.fixable) else "手で直す"
        unreal.log("重なり [{}] {} / {} : {}（{:.1f} × {:.1f} cm）".format(
            mark, a.label(), b.label(), FACE_NAMES[(axis, sign)], w1, w2))

    moves, unfixable = plan_fixes(overlaps)
    fix_actors = set(path for path, _ in moves)
    summary = "面の重なり: {} 件（自動で直せる箱 {} 個、手で直すもの {} 件）。調べた箱 {} 個、調べなかった形 {} 個".format(
        len(overlaps), len(fix_actors), len(unfixable), len(boxes), skipped)
    unreal.log_warning(summary)

    involved = []
    for a, b, *_ in overlaps:
        for x in (a.actor, b.actor):
            if x not in involved:
                involved.append(x)
    if involved and not DRY_RUN:
        actor_subsystem.set_selected_level_actors(involved)

    if DRY_RUN or not moves:
        return

    answer = unreal.EditorDialog.show_message(
        "面の重なり（チカチカ）",
        summary + "\n\nレベルに直接置いた箱 {} 個を、重なった面から {} cm 引っ込めますか？\n（部屋などの箱は動かしません。Cmd+Z で戻せます）".format(len(fix_actors), FIX_OFFSET),
        unreal.AppMsgType.YES_NO)
    if answer != unreal.AppReturnType.YES:
        unreal.log("直さずに終わりました（一覧はアウトプットログを見てください）")
        return

    with unreal.ScopedEditorTransaction("面の重なりを直す"):
        for (path, axis), (box, sign) in moves.items():
            box.actor.modify()
            if sign == 0:
                # 両側の面が重なっている: その軸だけ両側から縮める
                if shrink_axis(box.actor, axis, FIX_OFFSET):
                    unreal.log("縮めた: {}  {} 方向を両側から {} cm".format(box.label(), AXIS_NAMES[axis], FIX_OFFSET))
                else:
                    unreal.log_warning("薄すぎて縮められません: {}".format(box.label()))
                continue
            delta = [0.0, 0.0, 0.0]
            delta[axis] = -sign * FIX_OFFSET   # 面の外向きと逆に動かす（引っ込める）
            loc = box.actor.get_actor_location()
            box.actor.set_actor_location(unreal.Vector(loc.x + delta[0], loc.y + delta[1], loc.z + delta[2]), False, False)
            unreal.log("動かした: {}  {} {:+.1f} cm".format(box.label(), AXIS_NAMES[axis], delta[axis]))
    unreal.log_warning("{} 個の箱を直しました。もう一度実行すると、残った重なりを確かめられます".format(len(fix_actors)))


main()
