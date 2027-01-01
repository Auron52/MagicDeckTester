#!/usr/bin/env python3
"""Per forecast game: units at the end of each round (from [fc-trace] 'turn k done'), then the [duel-cf] line that
closes it (made = a set game; main = the main forecast). Sequential replay (--threads 1, worlds serial)."""
import re, sys, collections
done = re.compile(r"\[fc-trace\] seed=(\d+) sample=(\d+) turn (\d+) done wall=([\d.]+)s units=(\d+)")
start = re.compile(r"\[fc-trace\] seed=(\d+) sample=(\d+) start ")
made = re.compile(r"\[duel-cf\] made set=(\S*) line_turn=(\d+) units=(\d+) fc=(\S+) base_units=(\d+).* adds=(\S*) sig=(\S+)")
main = re.compile(r"\[duel-cf\] main fc=(\S+) units=(\d+) sig=(\S+)")
cur = None; games = []
for line in open(sys.argv[1], errors="replace"):
    m = start.search(line)
    if m: cur = {"rounds": [], "wall": []}; continue
    m = done.search(line)
    if m and cur is not None: cur["rounds"].append(int(m.group(5))); cur["wall"].append(float(m.group(4))); continue
    m = made.search(line)
    if m and cur is not None:
        cur.update(kind="set", set=m.group(1), units=int(m.group(3)), fc=m.group(4), base=int(m.group(5)), adds=m.group(6), sig=m.group(7))
        games.append(cur); cur = None; continue
    m = main.search(line)
    if m and cur is not None:
        cur.update(kind="main", units=int(m.group(2)), fc=m.group(1), sig=m.group(3)); games.append(cur); cur = None
mains = {g["fc"]: g for g in games if g["kind"] == "main"}
tot = collections.Counter(); n = collections.Counter(); prefix_u = 0; set_u = 0; same_main = 0; same_sig_u = 0
seen = collections.defaultdict(set)
for g in games:
    r = g["rounds"]; inc = [r[0]] + [r[i] - r[i-1] for i in range(1, len(r))]
    if g["kind"] == "main":
        seen[g["fc"]].add(g["sig"]); print("MAIN", g["fc"], "rounds", inc, "wall", g["wall"][-1] if g["wall"] else None); continue
    ats = [int(a.split("@")[1][0]) for a in g["adds"].split("|") if "@" in a]
    mx = max(ats) if ats else 0
    set_u += g["units"]
    # the rounds before max_at replay the set game without the max_at additions (an identity under a per-turn cache scope)
    if mx >= 2: prefix_u += sum(inc[:mx-1])
    if g["sig"] in seen[g["fc"]]: same_sig_u += g["units"]
    seen[g["fc"]].add(g["sig"])
    same_main += 1 if g["fc"] in mains and g["sig"] == mains[g["fc"]]["sig"] else 0
    tot[mx] += g["units"]; n[mx] += 1
    print("SET ", g["fc"], "max_at", mx, "rounds", inc, "units", g["units"], "wall", g["wall"][-1] if g["wall"] else None, g["adds"][:90])
print("set games", sum(n.values()), "units", set_u, "by max_at", dict(n), {k: tot[k] for k in tot})
print("prefix units (rounds < max_at)", prefix_u, "= %.1f%%" % (100.0 * prefix_u / max(1, set_u)))
print("games whose output equals their main game:", same_main, "; units of games repeating an earlier output of their forecast:", same_sig_u,
      "= %.1f%%" % (100.0 * same_sig_u / max(1, set_u)))
