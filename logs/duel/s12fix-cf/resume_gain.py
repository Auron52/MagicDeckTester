#!/usr/bin/env python3
"""What MTG_DUEL_FC_ADD_RESUME would save on a MTG_DUEL_CF_TRACE + MTG_DUEL_FC_TRACE replay (sequential worlds): for each
addition set game with max entry round a >= 2, is its PARENT (the set without the round-a additions; the main game when
empty) a game of the same forecast made EARLIER (so its snapshot exists), and how many units its rounds 1..a-1 cost."""
import re, sys
done = re.compile(r"\[fc-trace\] seed=\d+ sample=\d+ turn (\d+) done wall=[\d.]+s units=(\d+)")
start = re.compile(r"\[fc-trace\] seed=\d+ sample=\d+ start ")
made = re.compile(r"\[duel-cf\] made set=(\S*) line_turn=(\d+) units=(\d+) fc=(\S+) ")
main = re.compile(r"\[duel-cf\] main fc=(\S+) units=(\d+)")
cur = None
seen = {}      # fc -> set of set-keys made so far ('' = main)
tot = saved_avail = saved_ideal = n = n_avail = n_a2 = 0
for line in open(sys.argv[1], errors="replace"):
    if start.search(line): cur = []; continue
    m = done.search(line)
    if m and cur is not None: cur.append(int(m.group(2))); continue
    m = main.search(line)
    if m and cur is not None: seen.setdefault(m.group(1), set()).add(""); cur = None; continue
    m = made.search(line)
    if not (m and cur is not None): continue
    key, units, fc = m.group(1), int(m.group(3)), m.group(4)
    ents = [e for e in key.split(",") if e]
    def at(e):
        num, dest, pos = e.split(":"); return (int(pos) >> 24) if dest == "8" else 0
    a = max([at(e) for e in ents] + [0])
    tot += units
    inc = [cur[0]] + [cur[i] - cur[i - 1] for i in range(1, len(cur))] if cur else []
    if a >= 2:
        n_a2 += 1
        pre = sum(inc[:a - 1])
        saved_ideal += pre
        parent = ",".join(e for e in ents if at(e) != a)
        parent = parent + "," if parent else ""
        if parent in seen.get(fc, set()): saved_avail += pre; n_avail += 1
    seen.setdefault(fc, set()).add(key)
    n += 1; cur = None
print(f"set games {n}, units {tot}; max_at>=2: {n_a2}; parent already made: {n_avail}")
print(f"prefix units if every parent existed: {saved_ideal} ({100.0*saved_ideal/max(1,tot):.1f}%)")
print(f"prefix units with the parent actually made earlier: {saved_avail} ({100.0*saved_avail/max(1,tot):.1f}%)")
