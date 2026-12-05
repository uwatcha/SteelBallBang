# Author: Claude
"""
スイッチの順序の謎解きを、部屋の位置・数、扉の位置・数、スイッチの位置・数、担当の扉、最初に開いている扉まで
全部変えながら調べて、良い問題を探すスクリプト。

使い方:
  python3 Scripts/SwitchPuzzleLayoutSearch.py Scripts/SwitchPuzzles/layout_sides.json
  python3 Scripts/SwitchPuzzleLayoutSearch.py Scripts/SwitchPuzzles/layout_sides.json --save-best out.json
  python3 Scripts/SwitchPuzzleSearch.py out.json --solve      # 保存した問題を確かめる・UE の設定を出す

設定（JSON）の "grid" に、マス目で置ける場所を書く（1文字 = 1マス）:
  H  大部屋（中央のスペース）。H のマスは全部つながって1つの場所になる。スタートはここ
  G  ゴールの部屋（必ず置く）
  g  ゴールの部屋の候補（g のどれか1つを選んで試す。G がない場合）
  .  小部屋を置いてもよいマス（置くかどうかも試す）
  #  何も置かない
隣り合うマス（上下左右）の間にだけ扉を置ける。同じ2つの場所の間には扉は1枚まで。

調べ方:
  1. 部屋の置き方・扉の置き方・スイッチの置き方（= 構造）を全部作る（多すぎるときはランダムに選ぶ）
     左右・上下に反転すると同じになる構造は1つにまとめる
  2. 構造ごとに、担当の扉と最初に開いている扉を全部（多すぎるときはランダムに）試し、幅優先探索で解く
  3. 構造ごとに一番良い問題を残し、全体で良い順に並べる
解く部分（状態 = 行ける場所 × 扉の開閉）は SwitchPuzzleSearch.py と同じ。
"""

import argparse
import itertools
import json
import os
import random
import sys
import time
from multiprocessing import Pool

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from SwitchPuzzleSearch import Puzzle, analyze, candidate_masks  # noqa: E402

DIRS = ((-1, 0), (1, 0), (0, -1), (0, 1))
HALL = "H"


# ===== マス目 =====

class Grid:
    def __init__(self, rows):
        self.rows = [r for r in rows]
        self.h = len(rows)
        self.w = max(len(r) for r in rows)
        self.rows = [r.ljust(self.w, "#") for r in self.rows]

    def at(self, r, c):
        if 0 <= r < self.h and 0 <= c < self.w:
            return self.rows[r][c]
        return "#"

    def cells(self, chars):
        return [(r, c) for r in range(self.h) for c in range(self.w) if self.rows[r][c] in chars]

    def symmetries(self):
        """マス目の形を変えない反転（恒等・上下・左右・両方）"""
        out = []
        for fr, fc in ((False, False), (True, False), (False, True), (True, True)):
            def f(cell, fr=fr, fc=fc):
                r, c = cell
                return (self.h - 1 - r if fr else r, self.w - 1 - c if fc else c)
            if all(self.at(*f((r, c))) == self.rows[r][c] for r in range(self.h) for c in range(self.w)):
                out.append(f)
        return out


def area_of(cell, grid, rooms, goal):
    """マスがどの場所か（大部屋は "H"、小部屋とゴールはマスそのもの、なければ None）"""
    ch = grid.at(*cell)
    if ch == "H":
        return HALL
    if cell == goal or cell in rooms:
        return cell
    return None


def adjacent_pairs(grid, rooms, goal):
    """扉を置ける場所の組 → その間の辺（マスの組）の一覧"""
    pairs = {}
    present = set(grid.cells("H")) | set(rooms) | {goal}
    for cell in present:
        for dr, dc in DIRS:
            other = (cell[0] + dr, cell[1] + dc)
            if other not in present:
                continue
            a = area_of(cell, grid, rooms, goal)
            b = area_of(other, grid, rooms, goal)
            if a == b:
                continue
            key = frozenset((a, b))
            pairs.setdefault(key, set()).add(frozenset((cell, other)))
    return pairs


def connected(areas, doors):
    """扉を全部開けたとき、大部屋から全部の場所に行けるか"""
    adj = {a: set() for a in areas}
    for d in doors:
        a, b = tuple(d)
        adj[a].add(b)
        adj[b].add(a)
    seen = {HALL}
    stack = [HALL]
    while stack:
        x = stack.pop()
        for y in adj[x]:
            if y not in seen:
                seen.add(y)
                stack.append(y)
    return len(seen) == len(areas)


def canonical(struct, syms):
    """反転して同じになる構造を1つにまとめるためのキー"""
    rooms, doors, switches, goal = struct
    keys = []
    for f in syms:
        fa = lambda a: a if a == HALL else f(a)  # noqa: E731
        k = (
            tuple(sorted(f(x) for x in rooms)),
            tuple(sorted(tuple(sorted(str(fa(a)) for a in d)) for d in doors)),
            tuple(sorted(f(x) for x in switches)),
            f(goal),
        )
        keys.append(repr(k))
    return min(keys)


# ===== 構造を作る =====

def structures_for(grid, a, rooms, goal, rng=None):
    """部屋の置き方が決まったとき、扉とスイッチの置き方を全部（rng があれば1つだけランダムに）作る"""
    pairs = adjacent_pairs(grid, rooms, goal)
    pair_keys = sorted(pairs.keys(), key=lambda k: sorted(map(str, k)))
    areas = [HALL, goal] + list(rooms)
    switch_spots = list(rooms) + ([HALL] if a.allow_hall_switch else [])
    lo_d, hi_d = a.min_doors, min(a.max_doors, len(pair_keys))
    lo_s, hi_s = a.min_switches, min(a.max_switches, len(switch_spots))

    def door_sets():
        if rng:
            for _ in range(50):
                k = rng.randint(lo_d, hi_d) if lo_d <= hi_d else -1
                if k < 0:
                    return
                ds = rng.sample(pair_keys, k)
                if connected(areas, ds):
                    yield ds
                    return
            return
        for k in range(lo_d, hi_d + 1):
            for ds in itertools.combinations(pair_keys, k):
                if connected(areas, ds):
                    yield ds

    def switch_sets():
        if lo_s > hi_s:
            return
        if rng:
            yield rng.sample(switch_spots, rng.randint(lo_s, hi_s))
            return
        for k in range(lo_s, hi_s + 1):
            yield from itertools.combinations(switch_spots, k)

    for ds in door_sets():
        for ss in switch_sets():
            yield (tuple(rooms), tuple(ds), tuple(ss), goal)


def room_sets(grid, a):
    slots = grid.cells(".")
    for k in range(a.min_rooms, min(a.max_rooms, len(slots)) + 1):
        yield from itertools.combinations(slots, k)


def goal_choices(grid):
    g = grid.cells("G")
    return g if g else grid.cells("g")


def all_structures(grid, a, syms):
    seen = set()
    for goal in goal_choices(grid):
        for rooms in room_sets(grid, a):
            for st in structures_for(grid, a, rooms, goal):
                key = canonical(st, syms)
                if key in seen:
                    continue
                seen.add(key)
                yield st


def random_structures(grid, a, syms, count, seed):
    rng = random.Random(seed)
    slots = grid.cells(".")
    goals = goal_choices(grid)
    seen = set()
    tries = 0
    while len(seen) < count and tries < count * 50:
        tries += 1
        k = rng.randint(a.min_rooms, min(a.max_rooms, len(slots)))
        rooms = tuple(sorted(rng.sample(slots, k)))
        goal = rng.choice(goals)
        for st in structures_for(grid, a, rooms, goal, rng):
            key = canonical(st, syms)
            if key not in seen:
                seen.add(key)
                yield st


# ===== 構造を問題にして解く =====

def area_name(area, room_names):
    return "Hall" if area == HALL else room_names[area]


def to_config(grid, st, puzzle_name):
    rooms, doors, switches, goal = st
    room_names = {cell: f"R{i + 1}" for i, cell in enumerate(sorted(rooms))}
    room_names[goal] = "G"
    pairs = adjacent_pairs(grid, rooms, goal)
    door_list = []
    for i, d in enumerate(sorted(doors, key=lambda d: sorted(area_name(x, room_names) for x in d))):
        a_, b_ = sorted((area_name(x, room_names) for x in d), key=lambda n: (n != "Hall", n))
        edge = sorted(sorted(e) for e in pairs[frozenset(d)])[0]  # 扉を置く辺（候補の最初のもの）
        door_list.append({"name": f"D{i + 1}", "between": [a_, b_], "edge": [list(edge[0]), list(edge[1])]})
    return {
        "puzzle_name": puzzle_name,
        "grid": grid.rows,
        "areas": ["Hall", "G"] + [room_names[c] for c in sorted(rooms)],
        "room_cells": {room_names[c]: list(c) for c in list(rooms) + [goal]},
        "doors": door_list,
        "switches": [{"name": f"S{i + 1}", "area": area_name(s, room_names)}
                     for i, s in enumerate(sorted(switches, key=lambda s: area_name(s, room_names)))],
        "start": "Hall",
        "goal": "G",
    }


def passes(r, a, n_switches):
    if not r["solvable"]:
        return False
    if r["presses"] < a.min_presses or r["presses"] > a.max_presses:
        return False
    if r["solutions"] > a.max_solutions:
        return False
    if r["locked"] < a.min_locked or r["traps"] > 0:
        return False
    if a.use_all_switches and r["used_switches"] < n_switches:
        return False
    if r["max_press_count"] > a.max_press_per_switch:
        return False
    if r["min_choices"] < a.min_choices:
        return False
    return True


def score(r, cfg):
    # 手数が多い・解き方が少ない・最初の一手で遠回りになる手が多い・閉じ込めが多い・部品が少ない、ほど良い
    parts = len(cfg["doors"]) + len(cfg["switches"])
    return (r["presses"], -r["solutions"], r["first_wrong_moves"], r["locked"], -parts)


def solve_structure(job):
    grid_rows, st, a, seed = job
    grid = Grid(grid_rows)
    cfg = to_config(grid, st, a.puzzle_name)
    p = Puzzle(cfg)
    ns, nd = len(p.switches), len(p.doors)
    if ns == 0 or nd == 0:
        return None
    full = (1 << nd) - 1
    masks = candidate_masks(p, a.min_doors_per_switch, min(a.max_doors_per_switch, nd))
    inits = range(1 << nd) if not a.all_closed else [0]
    total = len(masks) ** ns * len(inits)
    rng = random.Random(seed)
    if total <= a.samples_per_structure:
        it = ((t, i) for t in itertools.product(masks, repeat=ns) for i in inits)
    else:
        it = ((tuple(rng.choice(masks) for _ in range(ns)), rng.choice(inits)) for _ in range(a.samples_per_structure))
    best = None
    seen = set()
    for toggles, init in it:
        # 動かない扉は置く意味がないので、どの扉も最低1つのスイッチが担当していること
        cover = 0
        for m in toggles:
            cover |= m
        if cover != full:
            continue
        key = (toggles, init)
        if key in seen:
            continue
        seen.add(key)
        r = analyze(p, list(toggles), init)
        if not passes(r, a, ns):
            continue
        sc = score(r, cfg)
        if best is None or sc > best[0]:
            best = (sc, toggles, init, r)
    if best is None:
        return None
    sc, toggles, init, r = best
    cfg["toggles"] = {s: p.names_of(toggles[i]) for i, s in enumerate(p.switches)}
    cfg["initial_open"] = p.names_of(init)
    summary = {k: r[k] for k in ("presses", "solutions", "locked", "first_moves", "first_wrong_moves", "reachable")}
    summary["path"] = [p.switches[si] for si, _ in r["path"]]
    summary["choices"] = r["choices"]
    return sc, cfg, summary


# ===== 表示 =====

def draw(cfg):
    """マス目の図。各マスに場所の名前、扉は辺に番号（D1 → 1）、スイッチのある場所は * を付ける"""
    grid = Grid(cfg["grid"])
    cell_area = {}
    for name, cell in cfg["room_cells"].items():
        cell_area[tuple(cell)] = name
    for cell in grid.cells("H"):
        cell_area[cell] = "Hall"
    has_switch = {s["area"] for s in cfg["switches"]}
    door_at = {}
    for d in cfg["doors"]:
        e = frozenset((tuple(d["edge"][0]), tuple(d["edge"][1])))
        door_at[e] = d["name"][1:]
    W = 7
    lines = []
    for r in range(grid.h + 1):
        # 横の辺の行
        row = ""
        for c in range(grid.w):
            up, dn = cell_area.get((r - 1, c)), cell_area.get((r, c))
            row += "+"
            if up is None and dn is None:
                seg = " " * W
            elif up == dn:
                seg = " " * W
            elif frozenset(((r - 1, c), (r, c))) in door_at:
                seg = ("D" + door_at[frozenset(((r - 1, c), (r, c)))]).center(W, "-")
            else:
                seg = "-" * W
            row += seg
        lines.append(row + "+")
        if r == grid.h:
            break
        # マスの行
        row = ""
        for c in range(grid.w + 1):
            lf, rt = cell_area.get((r, c - 1)), cell_area.get((r, c))
            e = frozenset(((r, c - 1), (r, c)))
            if lf is None and rt is None:
                row += " "
            elif lf == rt:
                row += " "
            elif e in door_at:
                row += door_at[e][-1]
            else:
                row += "|"
            if c < grid.w:
                name = cell_area.get((r, c))
                if name is None:
                    row += " " * W
                else:
                    label = name + ("*" if name in has_switch and (name != "Hall" or c == grid.cells("H")[0][1]) else "")
                    row += label.center(W)
        lines.append(row)
    return "\n".join(lines)


def describe(rank, sc, cfg, s):
    out = [f"===== 候補 {rank}: 最短 {s['presses']} 手 / 最短の押し方 {s['solutions']} 通り / "
           f"閉じ込め {s['locked']} 個 / 最初に押せる {s['first_moves']} 個のうち遠回り {s['first_wrong_moves']} 個 ====="]
    out.append(draw(cfg))
    out.append("（* = スイッチがある場所、辺の数字 = 扉の番号）")
    for d in cfg["doors"]:
        start = "（最初から開いている）" if d["name"] in cfg["initial_open"] else ""
        out.append(f"  {d['name']}: {d['between'][0]} - {d['between'][1]}{start}")
    for sw in cfg["switches"]:
        out.append(f"  {sw['name']}（{sw['area']}）→ {', '.join(cfg['toggles'][sw['name']])}")
    out.append(f"  解き方の一例: {' → '.join(s['path'])}")
    out.append(f"  各手で押せるスイッチの数（直前に押したものを除く）: {' / '.join(map(str, s['choices']))}")
    return "\n".join(out)


def main():
    ap = argparse.ArgumentParser(description="部屋・扉・スイッチの配置まで全パターン調べる")
    ap.add_argument("config", help="マス目（grid）を書いた JSON")
    ap.add_argument("--min-rooms", type=int, help="小部屋の数の下限（JSON の値より優先）")
    ap.add_argument("--max-rooms", type=int)
    ap.add_argument("--min-doors", type=int)
    ap.add_argument("--max-doors", type=int)
    ap.add_argument("--min-switches", type=int)
    ap.add_argument("--max-switches", type=int)
    ap.add_argument("--allow-hall-switch", action="store_true", help="大部屋にもスイッチを置いてよい")
    ap.add_argument("--min-doors-per-switch", type=int, default=1)
    ap.add_argument("--max-doors-per-switch", type=int, default=3)
    ap.add_argument("--all-closed", action="store_true", help="最初は扉を全部閉じる（大部屋にスイッチが要る）")
    ap.add_argument("--min-presses", type=int, default=5)
    ap.add_argument("--max-presses", type=int, default=99)
    ap.add_argument("--max-solutions", type=int, default=1, help="最短の押し方が何通りまでなら良いか")
    ap.add_argument("--min-locked", type=int, default=1, help="閉じ込め（大部屋に戻れない状態）の数の下限")
    ap.add_argument("--max-press-per-switch", type=int, default=99, help="解き方の中で、同じスイッチを押してよい回数の上限（1 なら同じ部屋に戻って押し直さない）")
    ap.add_argument("--min-choices", type=int, default=1, help="解き方の各手で、押せるスイッチの数の下限（直前に押したものを除く）")
    ap.add_argument("--use-all-switches", action="store_true", help="全部のスイッチを使わないと解けない問題だけにする")
    ap.add_argument("--max-structures", type=int, default=20000, help="構造がこれより多ければ、この数だけランダムに選ぶ")
    ap.add_argument("--samples-per-structure", type=int, default=0,
                    help="構造ごとに試す担当の扉の組み合わせの数の上限。0 なら、全体で --total-samples になるように自動で決める（最低 3000）")
    ap.add_argument("--total-samples", type=int, default=5000000, help="全体で試す問題の数の目安（--samples-per-structure が 0 のとき）")
    ap.add_argument("--top", type=int, default=5)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--workers", type=int, default=os.cpu_count() or 1)
    ap.add_argument("--save-best", help="候補1を保存する JSON のパス（SwitchPuzzleSearch.py --solve で読める）")
    a = ap.parse_args()

    with open(a.config, encoding="utf-8") as f:
        cfg = json.load(f)
    # JSON の値を初期値に使う（コマンドラインが優先）
    defaults = {"min_rooms": 2, "max_rooms": 4, "min_doors": 3, "max_doors": 7, "min_switches": 2, "max_switches": 4}
    for k, v in defaults.items():
        if getattr(a, k) is None:
            setattr(a, k, cfg.get(k, v))
    a.puzzle_name = cfg.get("puzzle_name", "P1")
    grid = Grid(cfg["grid"])
    syms = grid.symmetries()
    if not grid.cells("H"):
        sys.exit("grid に大部屋（H）がありません")
    if not goal_choices(grid):
        sys.exit("grid にゴール（G か g）がありません")

    t0 = time.time()
    structs = []
    for st in all_structures(grid, a, syms):
        structs.append(st)
        if len(structs) > a.max_structures:
            break
    if len(structs) > a.max_structures:
        print(f"構造が {a.max_structures:,} 個より多いので、{a.max_structures:,} 個をランダムに選びます", file=sys.stderr)
        structs = list(random_structures(grid, a, syms, a.max_structures, a.seed))
    else:
        print(f"構造（部屋・扉・スイッチの置き方）は全部で {len(structs):,} 個（反転して同じものは除く）", file=sys.stderr)

    if a.samples_per_structure <= 0:
        a.samples_per_structure = max(3000, a.total_samples // max(1, len(structs)))
    print(f"構造ごとに最大 {a.samples_per_structure:,} 通りの担当の扉を試します", file=sys.stderr)

    jobs = [(grid.rows, st, a, a.seed + i) for i, st in enumerate(structs)]
    results = []
    done = 0
    with Pool(a.workers) as pool:
        for res in pool.imap_unordered(solve_structure, jobs, chunksize=16):
            done += 1
            if res:
                results.append(res)
            if done % 500 == 0 or done == len(jobs):
                print(f"\r  {done:,} / {len(jobs):,} 構造を調べた（条件に合う構造 {len(results):,} 個、{time.time() - t0:.0f} 秒）",
                      end="", file=sys.stderr)
    print(file=sys.stderr)

    if not results:
        print("条件に合う問題が見つかりませんでした。--min-presses を下げる、--max-solutions を上げる、"
              "部屋・扉・スイッチの数の範囲を広げる、などを試してください")
        return
    results.sort(key=lambda x: x[0], reverse=True)
    for rank, (sc, c, s) in enumerate(results[: a.top], 1):
        print(describe(rank, sc, c, s))
        print()

    if a.save_best:
        with open(a.save_best, "w", encoding="utf-8") as f:
            json.dump(results[0][1], f, ensure_ascii=False, indent=2)
        print(f"候補 1 を {a.save_best} に保存しました。UE の設定は次で出せます:")
        print(f"  python3 Scripts/SwitchPuzzleSearch.py {a.save_best} --solve")


if __name__ == "__main__":
    main()
