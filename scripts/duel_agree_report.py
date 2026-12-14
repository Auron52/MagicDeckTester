#!/usr/bin/env python3
"""The duel AGREEMENT METRIC report ([agree] lines, MTG_DUEL_AGREE=1; docs/design/duel-nc.md 7.8).

usage: duel_agree_report.py LABEL=<batch.err>[@<trace dir>] [LABEL=...] [--dis LABEL]
       (a LABEL that prefixes job names, "TP" for TP__..., selects those jobs out of a shared batch)

One [agree] record = a forecast of the active side X's rest of turn (its CAST_SPELL / PLAY_LAND lines) vs what X really
did. Two kinds: "probe draw-step" (the responder Y's model of X played by X's own engine; with an ORACLE run of the same
engine on X's real state) and "window ..." / "fov ..." (a searched response window's own forecast).
  seq   = the model's whole rest-of-turn equals the real one;  first = the first action (or "none") equals it.
  oseq  = the ORACLE equals the real one (probe only): what is NOT information (Y's responses, blocks, warm state).
  mo    = the model equals the oracle (probe only): the information gap alone.
  rev / hu / hm / kt = X's hand revealed to Y / X's hand cards Y does not know / the model's hand cards that are not X's
          real ones / X's library top cards X knows privately.

Each probe disagreement (seq = 0) is put in ONE class, first that applies:
  ORACLE AGREES (oseq = 1, so the gap is the model's information):
    info:hand     the model's hand is not X's (hm > 0: no reveal, or a card drawn since it ended)
    info:top      X knows its library top (kt > 0: Ponder / Brainstorm / scry) and Y does not
    info:draw     a card drawn inside the turn before the divergence (the model's draw is a sample of X's library)
    info:other    none of the above -- a defect candidate: root-cause it
  ORACLE DISAGREES (oseq = 0, not information):
    resp          Y responded during X's turn (a RESPONSE / spell / ability of Y in the trace)
    combat        the divergence is after combat (blocks: the probe's are notional, the real ones Y's search)
    engine:other  none of the above -- a defect candidate: root-cause it
The trace directory (--game-trace-dir of the run) supplies Y's responses; without it the resp class is not detected.
"""
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

PAT = re.compile(r"\[agree\] job=(\S+) gi=(\d+) round=(\d+) active=(\S+) turn=(\d+) window=(.+?) chose=(.*?) "
                 r"rev=(-?\d+) hu=(-?\d+) hm=(-?\d+) kt=(-?\d+) oseq=(-?\d) mo=(-?\d) first=(-?\d) seq=(-?\d) "
                 r"npred=(\d+) nreal=(\d+) pred=\[(.*?)\] real=\[(.*?)\] orc=\[(.*?)\] predx=\[(.*?)\] orcx=\[(.*?)\] "
                 r"realx=\[(.*?)\]$")
KEYS = ("job", "gi", "round", "active", "turn", "window", "chose", "rev", "hu", "hm", "kt", "oseq", "mo", "first", "seq",
        "npred", "nreal", "pred", "real", "orc", "predx", "orcx", "realx")
INTS = {"gi", "round", "turn", "rev", "hu", "hm", "kt", "oseq", "mo", "first", "seq", "npred", "nreal"}


def deck_of(job):
    m = re.match(r"[A-Za-z0-9]+__([a-z_]+?)__", job)
    return m.group(1) if m else job


def split(s):
    return [e for e in s.split(" ; ") if e] if s else []


def parse(path):
    out = []
    with open(path, errors="replace") as f:
        for line in f:
            m = PAT.search(line.rstrip("\n"))
            if not m:
                if "[agree]" in line:
                    raise ValueError(f"malformed [agree] line in {path}: {line[:160].rstrip()}")
                continue
            r = dict(zip(KEYS, m.groups()))
            for k in INTS:
                r[k] = int(r[k])
            for k in ("pred", "real", "orc", "predx", "orcx", "realx"):
                r[k] = split(r[k])
            r["deck"] = deck_of(r["job"])
            r["probe"] = r["window"].startswith("probe")
            out.append(r)
    return out


def responses(trace_dir):
    """(job, gi, round, active) -> number of the other side's responses in that turn (RESPONSE / spell / ability)."""
    out = defaultdict(int)
    if trace_dir is None:
        return out
    for p in Path(trace_dir).glob("*_duel.json"):
        try:
            d = json.loads(p.read_text())
        except (OSError, ValueError):
            continue
        for s in d.get("steps", []):
            act, actor = s.get("active"), s.get("actor")
            if act and actor and act != actor and s.get("kind") in ("RESPONSE", "CAST_SPELL", "ABILITY"):
                out[(d.get("job"), d.get("gi"), s.get("round"), act)] += 1
    return out


def divergence(p, q):
    i = 0
    while i < len(p) and i < len(q) and p[i] == q[i]:
        i += 1
    return i


def decisions_before(full, n):
    """The full lines ("PHASE TYPE card") up to the n-th decision line (exclusive), and the phase of that decision."""
    seen = 0
    pre = []
    for e in full:
        typ = e.split(" ")[1] if " " in e else ""
        if typ != "DRAW":
            if seen == n:
                return pre, e.split(" ")[0]
            seen += 1
        pre.append(e)
    return pre, None


def classify(r, resp):
    if r["oseq"] == 1:
        if r["hm"] > 0:
            return "info:hand"
        if r["kt"] > 0:
            return "info:top"
        d = divergence(r["pred"], r["real"])
        for full in (r["predx"], r["realx"]):
            pre, _ = decisions_before(full, d)
            if any(e.split(" ")[1] == "DRAW" for e in pre if " " in e):
                return "info:draw"
        return "info:other"
    if resp.get((r["job"], r["gi"], r["round"], r["active"]), 0) > 0:
        return "resp"
    d = divergence(r["orc"], r["real"])
    for full in (r["orcx"], r["realx"]):
        _, ph = decisions_before(full, d)
        if ph == "MAIN_2":
            return "combat"
    return "engine:other"


def rate(rs, key):
    rs = [r for r in rs if r[key] >= 0]
    if not rs:
        return "    -      "
    k = sum(r[key] for r in rs)
    return f"{k:3d}/{len(rs):<3d} {100.0 * k / len(rs):5.1f}%"


def main():
    args = sys.argv[1:]
    dis = None
    if "--dis" in args:
        i = args.index("--dis")
        dis = args[i + 1]
        del args[i:i + 2]
    specs = []
    for a in args:
        label, spec = a.split("=", 1)
        path, _, tr = spec.partition("@")
        specs.append((label, path, tr))
    path_uses = Counter(path for _, path, _ in specs)
    arms, resp = {}, {}
    for label, path, tr in specs:
        rs = parse(path)
        # One batch may hold both arms: a label that is a job-name prefix ("TP" for TP__...) selects its own jobs.
        # When the same batch is named more than once, select STRICTLY: if one arm is absent, reusing the other arm
        # as both labels would produce a plausible-looking, false report.
        if path_uses[path] > 1 or any(r["job"].startswith(label + "__") for r in rs):
            rs = [r for r in rs if r["job"].startswith(label + "__")]
        if not rs:
            raise SystemExit(f"{label}: no [agree] records in {path}")
        arms[label] = rs
        resp[label] = responses(tr or None)
    for label, rs in arms.items():
        print(f"== {label}: {len(rs)} records")
        for kind in ("probe", "window"):
            ks = [r for r in rs if r["probe"] == (kind == "probe")]
            if not ks:
                continue
            inf = [r for r in ks if r["npred"] or r["nreal"] or r["orc"]]
            print(f"  {kind:6s} informative n={len(inf)}: model first {rate(inf, 'first')}  model seq {rate(inf, 'seq')}"
                  f"  oracle seq {rate(inf, 'oseq')}  model==oracle {rate(inf, 'mo')}")
            if kind == "probe":
                rv = [r for r in inf if r["rev"] == 1 and r["hm"] == 0]
                print(f"    hand fully known (rev=1, hm=0) n={len(rv)}: model seq {rate(rv, 'seq')}  oracle seq "
                      f"{rate(rv, 'oseq')}  model==oracle {rate(rv, 'mo')}")
                rk = [r for r in rv if r["kt"] == 0]
                print(f"    ...and no private top (kt=0) n={len(rk)}: model seq {rate(rk, 'seq')}  oracle seq "
                      f"{rate(rk, 'oseq')}  model==oracle {rate(rk, 'mo')}")
            by = defaultdict(list)
            for r in inf:
                by[r["deck"] + " / " + r["active"]].append(r)
            for k in sorted(by):
                print(f"    {k:30s} n={len(by[k]):3d} model seq {rate(by[k], 'seq')}  oracle seq {rate(by[k], 'oseq')}"
                      f"  model==oracle {rate(by[k], 'mo')}")
            if kind == "probe":
                cls = defaultdict(int)
                for r in inf:
                    if r["seq"] == 0:
                        cls[classify(r, resp[label])] += 1
                print("    disagreement classes: " + ", ".join(f"{k}={v}" for k, v in sorted(cls.items())))
    if dis is not None:
        print(f"\n== probe disagreements ({dis}, seq=0)")
        for r in arms[dis]:
            if r["probe"] and r["seq"] == 0:
                c = classify(r, resp[dis])
                print(f"  [{c}] {r['job']} gi={r['gi']} R{r['round']} T{r['turn']} {r['active']} rev={r['rev']} "
                      f"hu={r['hu']} hm={r['hm']} kt={r['kt']} oseq={r['oseq']} mo={r['mo']}\n"
                      f"      model : {' ; '.join(r['predx'])}\n      oracle: {' ; '.join(r['orcx'])}\n"
                      f"      real  : {' ; '.join(r['realx'])}")


if __name__ == "__main__":
    main()
