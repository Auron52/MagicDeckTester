#!/usr/bin/env python3
"""Partial-line payment measurement on the USER's reference games (READ-ONLY on references/).

Arms, per reference:
  H  the reference replayed as saved: every side channel the checker reconstructs, including the
     witnessed payment pins (--tap-pref, recorded_tap_prefs) and the human's manual taps (tap= tokens
     in the "**" sequence). Must reproduce (ok / repaired / beaten) or the reference is SKIPPED.
  P  the same replay with turn T's payment pins AND manual taps removed (everything else kept, incl.
     need=), so the engine pays each committed segment of turn T itself, knowing only that segment --
     exactly what the viewer does today. One P walk per pinned turn; it stops at the first aligned
     frame of a later turn (state compared to H's there) or runs to its verdict.

The walk is test/viewer_protocol_check.py's own `_walk_reference` (imported, unmodified on disk); a
hook is spliced into an in-memory copy of its source to observe every aligned frame (dec = the replay,
rd = the recording). Output: one JSON line per reference.
"""
import argparse, collections, copy, json, os, sys, time, types
from multiprocessing import Pool

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
VPC = os.path.join(ROOT, "test", "viewer_protocol_check.py")

V = None                 # the patched checker module (per process)
HOOK_LOG = None          # list of aligned-frame records for the current walk
DROP_TURN = None         # turn whose pins / manual taps are removed (None = arm H)
STOP_AFTER = None        # stop the walk at the first aligned frame whose turn > this
STRIP_NEED = False       # arm P0: also strip the viewer's need= untap demand from turn DROP_TURN


class PLStop(Exception):
    pass


def _state(fr):
    me = fr.get("me") or {}
    opp = fr.get("opponent") or {}
    return {
        "hand": sorted(c.get("name", "") for c in (me.get("hand") or [])),
        "bf": sorted([str(pp.get("name")), bool(pp.get("tapped"))] for pp in (me.get("battlefield") or [])),
        "bfn": sorted(([str(pp.get("name")), pp.get("num") if isinstance(pp.get("num"), int) else -1]
                       for pp in (me.get("battlefield") or [])), key=lambda x: (x[0], x[1])),
        "tapped_nums": sorted(pp.get("num") if isinstance(pp.get("num"), int) else -1
                              for pp in (me.get("battlefield") or []) if pp.get("tapped")),
        "life": me.get("life"),
        "olife": opp.get("life") if isinstance(opp, dict) else None,
        "gy": sorted(c.get("name", "") if isinstance(c, dict) else str(c) for c in (me.get("graveyard") or [])),
        "lib": me.get("library_size"),
    }


def _hook(dec, rd, entry, ri):
    t = V._tkey(dec)
    rec = {"ri": ri, "turn": t, "phase": dec.get("phase"), "type": dec.get("type"),
           "src": dec.get("source"), "ord": rd.get("main_ordinal"),
           "cur": _state(dec), "rec": _state(rd), "chosen": entry.get("chosen")}
    if STOP_AFTER is not None and isinstance(t, int) and t > STOP_AFTER:
        rec["boundary"] = True
        HOOK_LOG.append(rec)
        raise PLStop()
    HOOK_LOG.append(rec)


def load_module():
    global V
    src = open(VPC).read()
    anchor = '        rd = kept[ri]["decision"]\n        # SKIPPED CONVOKE-BODY FRAMES'
    assert src.count(anchor) == 1, "hook anchor not found"
    src = src.replace(anchor, '        rd = kept[ri]["decision"]\n        _PL_HOOK(dec, rd, kept[ri], ri)\n'
                      '        # SKIPPED CONVOKE-BODY FRAMES')
    m = types.ModuleType("vpc_pl")
    m.__file__ = VPC
    saved = sys.argv
    sys.argv = [VPC]
    try:
        exec(compile(src, VPC, "exec"), m.__dict__)
    finally:
        sys.argv = saved
    m._PL_HOOK = lambda dec, rd, entry, ri: _hook(dec, rd, entry, ri)
    orig_tp = m.recorded_tap_prefs
    orig_sca = m.side_channel_args

    def tp(decisions):
        p = orig_tp(decisions)
        if DROP_TURN is None:
            return p
        return {k: v for k, v in p.items() if k[0] != DROP_TURN}

    def strip(decisions):
        if DROP_TURN is None:
            return decisions
        out = []
        for d in decisions:
            dec = d.get("decision", {})
            co = d.get("cast_order")
            gone = ("tap=", "need=") if STRIP_NEED else ("tap=",)
            if dec.get("type") == "main_phase" and co and m._tkey(dec) == DROP_TURN \
                    and any(str(x).startswith(gone) for x in co):
                d = dict(d)
                nco = [x for x in co if not str(x).startswith(gone)]
                if len([x for x in nco if x not in ("*", "**")]) == 0:
                    d.pop("cast_order", None)
                else:
                    d["cast_order"] = nco
            out.append(d)
        return out

    def sca(decisions, *a, **k):
        return orig_sca(strip(decisions), *a, **k)

    m.recorded_tap_prefs = tp
    m.side_channel_args = sca
    V = m


def walk(path, pin, orchard, drop=None, stop_after=None, strip_need=False, viewer_bound=False):
    global HOOK_LOG, DROP_TURN, STOP_AFTER, STRIP_NEED
    HOOK_LOG, DROP_TURN, STOP_AFTER, STRIP_NEED = [], drop, stop_after, strip_need
    meta = {}
    t0 = time.monotonic()
    try:
        ok, kind, detail = V.walk_reference(path, valve=None if viewer_bound else V.VALVE_POSITIONS, pin_lines=pin,
                                            orchard_tap=orchard, metadata=meta)
        stopped = False
    except PLStop:
        ok, kind, detail, stopped = True, "stopped", "", True
    except Exception as e:  # noqa
        ok, kind, detail, stopped = False, "harness", repr(e)[:300], False
    log = HOOK_LOG
    HOOK_LOG, DROP_TURN, STOP_AFTER, STRIP_NEED = None, None, None, False
    return {"ok": ok, "kind": kind, "detail": detail[:600], "stopped": stopped,
            "frames": log, "secs": round(time.monotonic() - t0, 2), "terminal": meta.get("terminal")}


GOOD = ("ok", "repaired", "beaten")


def _turns_of(ref):
    """Turns to test in arm P: those with a witnessed payment pin, a manual tap, or a need= demand."""
    global DROP_TURN
    DROP_TURN = None
    tp = V.recorded_tap_prefs(ref["decisions"])
    taps, needs = collections.defaultdict(list), collections.defaultdict(list)
    for d in ref["decisions"]:
        dec = d.get("decision", {})
        if dec.get("type") == "main_phase":
            co = d.get("cast_order") or []
            tk = [x for x in co if str(x).startswith("tap=")]
            nk = [x for x in co if str(x).startswith("need=")]
            if tk:
                taps[V._tkey(dec)] += tk
            if nk:
                needs[V._tkey(dec)] += nk
    turns = {k[0] for k in tp} | set(taps) | set(needs)
    return tp, taps, needs, sorted(x for x in turns if isinstance(x, int))


def _modes(path):
    m = [(False, False), (True, False)]
    if V._needs_orchard_fallback(path):
        m += [(False, True), (True, True)]
    # Last resort, as the checker's CLI does for a truncated failure: the viewer's own plan-space bound.
    m += [(False, False, True), (True, False, True)]
    return m


def do_task(task):
    """task = (path, None) -> arm H (+ metadata); (path, turn, mode) -> arm P (and P0 when need= is present)."""
    if V is None:
        load_module()
    path = task[0]
    ref = json.load(open(path))
    out = {"path": path, "deck": os.path.relpath(path, "references").split("/")[0], "task": "h" if task[1] is None else task[1]}
    if task[1] is None:
        first = None
        for md in _modes(path):
            r = walk(path, md[0], md[1], viewer_bound=len(md) > 2)
            if r["ok"] and r["kind"] in GOOD:
                out["mode"] = md
                out["h"] = {"kind": r["kind"], "secs": r["secs"], "terminal": r["terminal"], "frames": r["frames"]}
                break
            if first is None:
                first = r
        else:
            out["skip"] = f"{first['kind']}: {first['detail'][:300]}"
        tp, taps, needs, turns = _turns_of(ref)
        out["pins"] = {str(k): v for k, v in tp.items()}
        out["taps"] = {str(k): v for k, v in taps.items()}
        out["needs"] = {str(k): v for k, v in needs.items()}
        out["turns"] = turns
        return out
    t, mode = task[1], task[2]
    out["mode"] = mode
    _, _, needs, _ = _turns_of(ref)
    arms = [("p", False)] + ([("p0", True)] if t in needs else [])
    for arm, sn in arms:
        r = walk(path, mode[0], mode[1], drop=t, stop_after=t, strip_need=sn, viewer_bound=len(mode) > 2)
        out[arm] = {"kind": r["kind"], "detail": r["detail"], "stopped": r["stopped"], "secs": r["secs"],
                    "terminal": r["terminal"],
                    "frames": [f for f in r["frames"] if isinstance(f["turn"], int) and f["turn"] >= t]}
    return out


def _plan_tasks(path):
    if V is None:
        load_module()
    ref = json.load(open(path))
    return [(path, t, (False, False)) for t in _turns_of(ref)[3]]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--threads", type=int, default=os.cpu_count())
    ap.add_argument("--only", nargs="*")
    ap.add_argument("--redo-modes", action="store_true",
                    help="re-run arm P for references whose arm H needed a non-plain mode")
    a = ap.parse_args()
    os.chdir(ROOT)
    import glob
    load_module()
    refs = a.only or sorted(glob.glob("references/**/claude_s*_gi*.json", recursive=True))
    try:
        times = json.load(open(os.path.join("test", "logs", "viewer_protocol_ref_times.json")))
    except Exception:
        times = {}
    done = set()
    hmodes = {}
    if os.path.exists(a.out):
        for line in open(a.out):
            try:
                d = json.loads(line)
            except Exception:
                continue
            done.add((d["path"], "h", ()) if d["task"] == "h" else (d["path"], int(d["task"]), tuple(d["mode"])))
            if d["task"] == "h" and d.get("mode"):
                hmodes[d["path"]] = tuple(d["mode"])
    tasks = []
    for p in refs:
        if a.redo_modes:
            m = hmodes.get(p)
            if m and tuple(m) != (False, False):
                tasks += [(p, t, m) for (_, t, _) in _plan_tasks(p)]
            continue
        tasks.append((p, None))
        tasks += _plan_tasks(p)
    def key(tk):
        return (tk[0], "h" if tk[1] is None else tk[1], tuple(tk[2]) if len(tk) > 2 else ())
    tasks = [tk for tk in tasks if key(tk) not in done]
    # Most expensive first: a reference's walk time, and an arm-P walk costs up to the same.
    tasks.sort(key=lambda tk: -float(times.get(tk[0], 999)))
    print(f"[measure] {len(tasks)} tasks over {len(refs)} references, {a.threads} workers", flush=True)
    t0 = time.monotonic()
    n = 0
    with open(a.out, "a") as fo, Pool(a.threads, maxtasksperchild=50) as pool:
        for res in pool.imap_unordered(do_task, tasks):
            fo.write(json.dumps(res) + "\n")
            fo.flush()
            n += 1
            if n % 200 == 0:
                print(f"[measure] {n}/{len(tasks)} in {time.monotonic() - t0:.0f}s", flush=True)
    print(f"[measure] DONE {n} in {time.monotonic() - t0:.0f}s", flush=True)


if __name__ == "__main__":
    main()
