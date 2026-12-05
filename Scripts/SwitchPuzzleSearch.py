# Author: Claude
"""
スイッチの順序の謎解き（Toggle スイッチと扉）を、全パターン調べて良い問題を探すスクリプト。

使い方:
  # 担当ドアが決まっていない設定 → たくさん作って良いものを選ぶ
  python3 Scripts/SwitchPuzzleSearch.py Scripts/SwitchPuzzles/plan2_rooms.json

  # 担当ドアが決まっている設定（"toggles" あり）→ 解いて詳しく表示する
  python3 Scripts/SwitchPuzzleSearch.py Scripts/SwitchPuzzles/plan2_rooms.json --solve

  # 生成した結果を JSON に保存し、あとで --solve で確かめる
  python3 Scripts/SwitchPuzzleSearch.py <設定> --save-best out.json

考え方:
  - 状態 = (今いる場所, 扉の開閉)。扉の開閉は扉ごとに 1 ビット
  - 開いている扉は自由に通れる（手数に数えない）。スイッチを押すと手数 +1、担当の扉が全部反転する
  - 押したあとは、そのスイッチの場所にいる。扉が閉じて閉じ込められることもある
  - 「行ける場所のまとまり」と「扉の開閉」の組を 1 つの状態とし、幅優先探索で最短の押し方を求める
  - 閉じ込め = スタートの場所に戻れない状態（小部屋に閉じ込められた）
  - 詰み = ゴールに着けなくなった状態。ただし Toggle は「今押したスイッチをもう一度押せば元に戻る」ので、
    Toggle だけの謎解きでは詰みは起きない（閉じ込められても、押し直して戻れる）。Reset スイッチは必須ではない

UE での対応（12/4 追加の機能）:
  - スイッチ: Mode = Toggle、Group Name = スイッチの名前（スイッチごとに別）、Puzzle Name = 謎解きの名前
  - 扉: Open When Odd Count = オン、More Switch Group Names = 担当してくれるスイッチの名前、
        最初に開いている扉は Start Open = オン
  - Reset スイッチ: Mode = Reset、Puzzle Name = 同じ名前
"""

import argparse
import itertools
import json
import random
import sys
from collections import deque


# ===== 設定の読み込み =====

class Puzzle:
    def __init__(self, cfg):
        self.cfg = cfg
        self.areas = list(cfg["areas"])
        self.area_index = {a: i for i, a in enumerate(self.areas)}
        self.doors = [d["name"] for d in cfg["doors"]]
        self.door_index = {d: i for i, d in enumerate(self.doors)}
        # 扉 i がつなぐ場所の組
        self.door_ends = []
        for d in cfg["doors"]:
            a, b = d["between"]
            self.door_ends.append((self.area_index[a], self.area_index[b]))
        # 扉の名前を書かずに常につながっている通路（"passages": [["A","B"], ...]）
        self.passages = [(self.area_index[a], self.area_index[b]) for a, b in cfg.get("passages", [])]
        self.switches = [s["name"] for s in cfg["switches"]]
        self.switch_area = [self.area_index[s["area"]] for s in cfg["switches"]]
        # Reset スイッチがある場所（押すと Toggle が全部 OFF = 扉が最初の状態に戻る）
        self.reset_areas = {self.area_index[a] for a in cfg.get("reset_areas", [])}
        self.start = self.area_index[cfg["start"]]
        self.goal = self.area_index[cfg["goal"]]

    def mask_of(self, door_names):
        m = 0
        for n in door_names:
            m |= 1 << self.door_index[n]
        return m

    def names_of(self, mask):
        return [d for i, d in enumerate(self.doors) if mask >> i & 1]


def component(p, area, open_mask):
    """open_mask の扉が開いているとき、area から行ける場所の集合（ビット）"""
    seen = 1 << area
    stack = [area]
    while stack:
        a = stack.pop()
        for i, (x, y) in enumerate(p.door_ends):
            if open_mask >> i & 1:
                for u, v in ((x, y), (y, x)):
                    if u == a and not seen >> v & 1:
                        seen |= 1 << v
                        stack.append(v)
        for x, y in p.passages:
            for u, v in ((x, y), (y, x)):
                if u == a and not seen >> v & 1:
                    seen |= 1 << v
                    stack.append(v)
    return seen


# ===== 1 つの問題を解く =====

def analyze(p, toggles, initial_open, want_paths=False):
    """
    toggles: スイッチごとの担当扉のビット
    initial_open: 最初に開いている扉のビット
    戻り値: 結果の辞書
    """
    comp_cache = {}

    def comp(area, mask):
        key = (area, mask)
        c = comp_cache.get(key)
        if c is None:
            c = component(p, area, mask)
            comp_cache[key] = c
        return c

    start_state = (comp(p.start, initial_open), initial_open)
    # 状態 = (行ける場所のまとまり, 扉の開閉)
    dist = {start_state: 0}
    count = {start_state: 1}          # 最短の押し方が何通りあるか
    parent = {start_state: None}      # 最短の押し方の 1 つを復元する
    edges = {}                         # 状態 -> [(スイッチ番号, 次の状態)]
    order = [start_state]
    q = deque([start_state])
    while q:
        s = q.popleft()
        reach, mask = s
        out = []
        for si, area in enumerate(p.switch_area):
            if not reach >> area & 1:
                continue
            nmask = mask ^ toggles[si]
            ns = (comp(area, nmask), nmask)
            out.append((si, ns))
            if ns not in dist:
                dist[ns] = dist[s] + 1
                count[ns] = count[s]
                parent[ns] = (s, si)
                order.append(ns)
                q.append(ns)
            elif dist[ns] == dist[s] + 1:
                count[ns] += count[s]
        edges[s] = out

    def is_goal(s):
        return s[0] >> p.goal & 1

    goal_states = [s for s in order if is_goal(s)]

    # ゴールに着ける状態（逆向きにたどる）
    rev = {s: [] for s in order}
    for s, out in edges.items():
        for _, ns in out:
            rev[ns].append(s)
    can_reach = set(goal_states)
    stack = list(goal_states)
    while stack:
        s = stack.pop()
        for ps in rev[s]:
            if ps not in can_reach:
                can_reach.add(ps)
                stack.append(ps)

    # 詰み: ゴールに着けない状態。Reset スイッチに行けるなら救える
    traps = [s for s in order if s not in can_reach]
    # 閉じ込め: スタートの場所に戻れない状態（押し直せば出られる）
    locked = [s for s in order if not s[0] >> p.start & 1]
    hard_traps = [s for s in traps if not any(s[0] >> a & 1 for a in p.reset_areas)]

    result = {
        "solvable": bool(goal_states),
        "reachable": len(order),
        "traps": len(traps),
        "hard_traps": len(hard_traps),
        "locked": len(locked),
    }
    if not goal_states:
        return result

    best = min(dist[s] for s in goal_states)
    result["presses"] = best
    result["solutions"] = sum(count[s] for s in goal_states if dist[s] == best)

    # 最初の一手のうち、遠回りになる手（最短の手順から外れる手）の数（迷わせる力の目安）
    first = edges[start_state]
    goal_dist = {}  # 各状態からゴールまでの最短手数（逆向きの幅優先探索）
    dq = deque(goal_states)
    for g in goal_states:
        goal_dist[g] = 0
    while dq:
        s2 = dq.popleft()
        for ps in rev[s2]:
            if ps not in goal_dist:
                goal_dist[ps] = goal_dist[s2] + 1
                dq.append(ps)
    result["first_moves"] = len(first)
    result["first_wrong_moves"] = sum(1 for _, ns in first if goal_dist.get(ns, 10**9) >= best)

    # 最短の押し方の 1 つ
    s = min((g for g in goal_states if dist[g] == best), key=lambda g: g[1])
    path = []
    while parent[s] is not None:
        ps, si = parent[s]
        path.append((si, s))
        s = ps
    path.reverse()
    result["path"] = path
    result["used_switches"] = len({si for si, _ in path})
    # [12/5] 同じスイッチを何回押すか（一番多いもの）
    result["max_press_count"] = max((sum(1 for si, _ in path if si == x) for x, _ in path), default=0)
    # [12/5] 各手で押せるスイッチの数（直前に押したスイッチは、押し直すと戻るだけなので数えない）
    choices = []
    pre_reach = start_state[0]
    prev = None
    for si, (reach, _) in path:
        choices.append(sum(1 for x, area in enumerate(p.switch_area) if pre_reach >> area & 1 and x != prev))
        pre_reach, prev = reach, si
    result["choices"] = choices
    result["min_choices"] = min(choices, default=0)
    return result


# ===== 表示 =====

def describe(p, toggles, initial_open, r):
    lines = []
    lines.append("担当の扉:")
    for si, name in enumerate(p.switches):
        lines.append(f"  {name}（{p.areas[p.switch_area[si]]}）→ {', '.join(p.names_of(toggles[si])) or 'なし'}")
    lines.append(f"最初に開いている扉: {', '.join(p.names_of(initial_open)) or 'なし'}")
    if not r["solvable"]:
        lines.append("解けません")
        return "\n".join(lines)
    lines.append(f"最短 {r['presses']} 手 / 最短の押し方 {r['solutions']} 通り / "
                 f"状態 {r['reachable']} 個のうち閉じ込め {r['locked']} 個・詰み {r['traps']} 個")
    lines.append(f"最初に押せるスイッチ {r['first_moves']} 個のうち、遠回りになるもの {r['first_wrong_moves']} 個")
    lines.append("解き方の一例:")
    for step, (si, (reach, mask)) in enumerate(r["path"], 1):
        where = [a for i, a in enumerate(p.areas) if reach >> i & 1]
        lines.append(f"  {step}. {p.switches[si]} を押す → 開いている扉: {', '.join(p.names_of(mask)) or 'なし'}"
                     f" / 行ける場所: {', '.join(where)}")
    return "\n".join(lines)


def ue_settings(p, toggles, initial_open, puzzle_name):
    lines = ["UE での設定:"]
    for name in p.switches:
        lines.append(f"  スイッチ {name}: Mode = Toggle / Group Name = {puzzle_name}_{name} / Puzzle Name = {puzzle_name}")
    for di, door in enumerate(p.doors):
        names = [f"{puzzle_name}_{p.switches[si]}" for si in range(len(p.switches)) if toggles[si] >> di & 1]
        start = "オン" if initial_open >> di & 1 else "オフ"
        lines.append(f"  扉 {door}: Open When Odd Count = オン / Start Open = {start} / "
                     f"More Switch Group Names = [{', '.join(names) or 'なし（ずっと動かない）'}]")
    for a in p.cfg.get("reset_areas", []):
        lines.append(f"  Reset スイッチ（{a}）: Mode = Reset / Puzzle Name = {puzzle_name}")
    return "\n".join(lines)


# ===== 生成 =====

def candidate_masks(p, lo, hi):
    n = len(p.doors)
    out = []
    for k in range(lo, hi + 1):
        for combo in itertools.combinations(range(n), k):
            m = 0
            for i in combo:
                m |= 1 << i
            out.append(m)
    return out


def passes(r, a):
    if not r["solvable"]:
        return False
    if r["presses"] < a.min_presses or r["presses"] > a.max_presses:
        return False
    if r["solutions"] > a.max_solutions:
        return False
    if r["locked"] < a.min_locked:
        return False
    if r["traps"] > a.max_traps:
        return False
    if r["used_switches"] < a.min_used_switches:
        return False
    if r["max_press_count"] > a.max_press_per_switch:
        return False
    if r["min_choices"] < a.min_choices:
        return False
    return True


def score(r):
    # 手数が多い・解き方が少ない・最初の一手で遠回りになる手が多い・閉じ込めが多い、ほど良い
    return (r["presses"], -r["solutions"], r["first_wrong_moves"], r["locked"])


def generate(p, a):
    rng = random.Random(a.seed)
    masks = candidate_masks(p, a.min_doors_per_switch, min(a.max_doors_per_switch, len(p.doors)))
    ns = len(p.switches)
    nd = len(p.doors)

    fixed_initial = p.cfg.get("initial_open", [])
    random_initial = a.random_initial or fixed_initial == "random"
    initial_choices = list(range(1 << nd)) if random_initial else [p.mask_of(fixed_initial)]

    total = len(masks) ** ns * len(initial_choices)
    exhaustive = total <= a.samples
    print(f"扉 {nd} 枚・スイッチ {ns} 個・組み合わせ {total:,} 通り → "
          f"{'全部調べます' if exhaustive else f'{a.samples:,} 通りをランダムに調べます'}", file=sys.stderr)

    if exhaustive:
        it = ((list(t), init) for t in itertools.product(masks, repeat=ns) for init in initial_choices)
    else:
        it = (([rng.choice(masks) for _ in range(ns)], rng.choice(initial_choices)) for _ in range(a.samples))

    found = {}
    tried = 0
    for toggles, init in it:
        tried += 1
        key = (tuple(toggles), init)
        if key in found:
            continue
        r = analyze(p, toggles, init)
        if passes(r, a):
            found[key] = r
    print(f"{tried:,} 通り調べて、条件に合うもの {len(found):,} 個", file=sys.stderr)
    ranked = sorted(found.items(), key=lambda kv: score(kv[1]), reverse=True)
    return ranked[: a.top]


def main():
    ap = argparse.ArgumentParser(description="スイッチの順序の謎解きを全パターン調べる")
    ap.add_argument("config", help="部屋・扉・スイッチを書いた JSON")
    ap.add_argument("--solve", action="store_true", help="設定の toggles を解いて表示する（生成しない）")
    ap.add_argument("--samples", type=int, default=200000, help="これ以下の組み合わせ数なら全部調べる。多ければこの数だけランダムに調べる")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--top", type=int, default=5, help="良いものを何個表示するか")
    ap.add_argument("--min-doors-per-switch", type=int, default=1)
    ap.add_argument("--max-doors-per-switch", type=int, default=3)
    ap.add_argument("--random-initial", action="store_true", help="最初に開いている扉も変えて探す")
    ap.add_argument("--min-presses", type=int, default=4, help="最短の手数の下限")
    ap.add_argument("--max-presses", type=int, default=99)
    ap.add_argument("--max-solutions", type=int, default=2, help="最短の押し方が何通りまでなら良いか")
    ap.add_argument("--min-locked", type=int, default=1, help="閉じ込め（スタートに戻れない状態）の数の下限")
    ap.add_argument("--max-traps", type=int, default=0, help="詰みの状態の数の上限（Toggle だけなら詰みは起きない）")
    ap.add_argument("--min-used-switches", type=int, default=0, help="解くのに使うスイッチの種類の下限")
    ap.add_argument("--max-press-per-switch", type=int, default=99, help="解き方の中で、同じスイッチを押してよい回数の上限")
    ap.add_argument("--min-choices", type=int, default=1, help="解き方の各手で、押せるスイッチの数の下限（直前に押したものを除く）")
    ap.add_argument("--save-best", help="一番良い問題を、toggles 入りの設定として保存する JSON のパス")
    a = ap.parse_args()

    with open(a.config, encoding="utf-8") as f:
        cfg = json.load(f)
    p = Puzzle(cfg)
    puzzle_name = cfg.get("puzzle_name", "P1")

    if a.solve:
        if "toggles" not in cfg:
            sys.exit("設定に \"toggles\" がありません")
        toggles = [p.mask_of(cfg["toggles"].get(s, [])) for s in p.switches]
        init = p.mask_of(cfg.get("initial_open", []))
        r = analyze(p, toggles, init)
        print(describe(p, toggles, init, r))
        print()
        print(ue_settings(p, toggles, init, puzzle_name))
        return

    ranked = generate(p, a)
    if not ranked:
        print("条件に合う問題が見つかりませんでした。--min-presses を下げる、--max-solutions を上げる、"
              "--random-initial を付ける、扉やスイッチを増やす、などを試してください")
        return
    for rank, ((toggles, init), r) in enumerate(ranked, 1):
        print(f"===== 候補 {rank} =====")
        print(describe(p, list(toggles), init, r))
        print()
    (toggles, init), _ = ranked[0]
    print(ue_settings(p, list(toggles), init, puzzle_name))

    if a.save_best:
        out = dict(cfg)
        out["toggles"] = {s: p.names_of(toggles[i]) for i, s in enumerate(p.switches)}
        out["initial_open"] = p.names_of(init)
        with open(a.save_best, "w", encoding="utf-8") as f:
            json.dump(out, f, ensure_ascii=False, indent=2)
        print(f"\n候補 1 を {a.save_best} に保存しました（--solve で確かめられます）")


if __name__ == "__main__":
    main()
