#!/usr/bin/env python3
"""Step 2 of docs/design/viewer-partial-line-payment-2026-12-25.md: arm PR = arm P (measure.py) plus the STATED REST.

For every committed main-phase segment of the tested turn T, the commit's "**" list also carries the rest of the turn
the human went on to play, as `rest=` tokens (src/ai/HumanStatedRest.h), built from the reference's own later steps:
  * each later main-phase commit of turn T: its land drop, casts, activations (cost from the plan's activation_cost,
    {T} from the card's oracle line) and cycles (cost from cards.json cycling_cost), in the recorded order;
  * the attackers the recording declared that turn (test/viewer_protocol_check.py recorded_attackers), placed after the
    pre-combat steps, for a pre-combat commit.
Only KNOWN objects are stated (the viewer can name nothing else): a card cast later is stated only when it was in hand,
in the graveyard or on the battlefield at the commit, or reached the hand without a draw (a tutor, a return, a put-back
top). A card that arrived by a draw of an unknown card is left out (census.py's class 3).
A commit that had no "**" list gets one (its own steps) only when it carries a rest.

Arms per (reference, turn): "p" (measure.py arm P) and "pr" (P + the stated rest); "h" per reference. Output records
have measure.py's shape, so analyze.py judges each arm: run it on the h+p records and on the h+pr records (pr renamed p).

Usage: measure_rest.py --out X.jsonl [--only refs...] [--threads N]
"""
import argparse, collections, json, os, re, sys, time
from multiprocessing import Pool

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import measure as M  # noqa: E402

ROOT = M.ROOT
CARDS = None
ADD_REST = False
SEARCH = os.environ.get("PS_SEARCH") == "1"   # arm PS: the search-stated rest instead of the human's
REST_LOG = None   # per walk: {main_ordinal: [rest tokens]} actually sent


def cards():
    global CARDS
    if CARDS is None:
        d = json.load(open(os.path.join(ROOT, "src", "cards", "data", "cards.json")))
        lst = d.get("cards", []) if isinstance(d, dict) else d
        CARDS = {c.get("name"): c for c in lst if isinstance(c, dict)}
    return CARDS


def act_cost(name, mana):
    """The activation's cost as text: the plan's mana part, plus {T} when the card's oracle line with that mana cost
    taps it (the first activated-ability line whose cost holds that mana and {T})."""
    c = cards().get(name) or {}
    mana = mana or ""
    for line in (c.get("oracle_text") or "").split("\n"):
        if ":" not in line:
            continue
        cost = line.split(":", 1)[0]
        syms = re.findall(r"\{[^}]*\}", cost)
        if "{T}" not in syms:
            continue
        m = "".join(s for s in syms if s != "{T}")
        if m == mana or (not mana and not m):
            return mana + "{T}"
    return mana


def cycling_cost(name):
    return ((cards().get(name) or {}).get("parameters") or {}).get("cycling_cost") or ""


def step_tokens(p):
    """The "**" step tokens of a recorded plan (land first), or None when a step has no simple token."""
    toks = []
    if p.get("land"):
        toks.append("land=" + p["land"])
    summ = p.get("summary") or ""
    for a in p.get("actions") or []:
        if a.get("dig"):
            if not summ.startswith("cycle "):
                return None
            toks.append("cycle=" + a["card"])
        elif a.get("landsedge") or a.get("sacout") or a.get("sac_mana"):
            return None                           # (before act: a sac outlet's step is not act=)
        elif a.get("activate"):
            if not isinstance(a.get("src_num"), int):
                return None
            toks.append("act=%s#%d" % (a["card"], a["src_num"]))
        elif a.get("verb") == "adventure":        # the adventure half rides its cast (linebuild.js sequenceToken)
            toks.append("cast=%s+adventure" % a["card"])
        elif a.get("verb"):                       # suspend=, channel=, ... (TurnSolver's HumanStepToken verbs)
            if a["verb"] not in ("suspend", "channel", "eternalize", "unearth", "retrace", "gycast", "casttop",
                                 "castexile"):
                return None
            toks.append("%s=%s" % (a["verb"], a["card"]))
        elif (a["card"] + " (vial)") in summ:     # an Aether Vial put names its creature with vial=
            toks.append("vial=" + a["card"])
        elif re.search(re.escape(a["card"]) + r" \((?!x=)", summ):
            return None                           # another marked form: no simple token, so not restated here
        else:
            toks.append("cast=" + a["card"])
    return toks


def rest_items(p, co):
    """(kind, ref, cost, name) for a later commit's steps, in its recorded order."""
    acts = list(p.get("actions") or [])
    summ = p.get("summary") or ""
    out = []
    order = [t for t in (co or []) if t not in ("*", "**") and not str(t).startswith(("tap=", "need=", "rest="))]
    if not order:
        order = step_tokens(p) or []
    used = set()
    for t in order:
        verb, _, rest = str(t).partition("=")
        if verb in ("land", "landafter"):
            out.append(("land", "", "", rest))
        elif verb == "cycle":
            out.append(("cycle", "", cycling_cost(rest), rest))
        elif verb == "act":
            name, _, num = rest.partition("#")
            num = re.match(r"\d+", num)
            num = int(num.group(0)) if num else None
            k = next((i for i, a in enumerate(acts) if i not in used and a.get("activate") and a.get("card") == name
                      and (num is None or a.get("src_num") == num)), None)
            if k is None:
                continue
            used.add(k)
            out.append(("act", str(num) if num else "", act_cost(name, acts[k].get("activation_cost")), name))
        elif verb == "cast":
            out.append(("cast", "", "", rest.split("+", 1)[0].split("#", 1)[0]))
    return out


def add_rest(decisions):
    """Arm PR: the stated rest on every committed main-phase decision of turn M.DROP_TURN."""
    T = M.DROP_TURN
    tk = M.V._tkey
    attackers = M.V.recorded_attackers(decisions).get(T, [])
    idx = [i for i, d in enumerate(decisions)
           if d.get("decision", {}).get("type") == "main_phase" and tk(d["decision"]) == T]
    commits = [(i, census_plan(decisions[i])) for i in idx]
    commits = [(i, p) for i, p in commits if p is not None and (p.get("actions") or p.get("land"))]
    out = list(decisions)
    for n, (i, p) in enumerate(commits):
        dec = decisions[i]["decision"]
        me = dec.get("me") or {}
        hand = collections.Counter(c.get("name") for c in me.get("hand") or [])
        gy = collections.Counter(c.get("name") if isinstance(c, dict) else str(c) for c in me.get("graveyard") or [])
        bf = {pp.get("num") for pp in me.get("battlefield") or []}
        bf_names = collections.Counter(pp.get("name") for pp in me.get("battlefield") or [])
        for a in p.get("actions") or []:     # this commit's own casts leave the hand
            if not a.get("activate") and hand.get(a.get("card"), 0) > 0:
                hand[a["card"]] -= 1
        if p.get("land") and hand.get(p["land"], 0) > 0:
            hand[p["land"]] -= 1
        toks, made = [], set()
        # An attacker by number when the board names it uniquely (the viewer's picker sends the number), else by name.
        nums = collections.defaultdict(list)
        for pp in me.get("battlefield") or []:
            nums[pp.get("name")].append(pp.get("num"))

        def atk_tok(a):
            ns = nums.get(a) or []
            return "rest=atk/%s//%s" % (ns[0] if len(ns) == 1 and isinstance(ns[0], int) else "", a)
        pre = dec.get("phase") == "pre_main"
        atk_done = not pre
        drawn = collections.Counter()
        putback = ""
        for j, q in commits[n + 1:]:
            for jj in range(i + 1, j + 1):
                dj = decisions[jj]["decision"]
                for dr in dj.get("drew") or []:
                    drawn[dr.get("card")] += 1
                putback += " ".join(x.get("text", "") for x in (dj.get("events") or []) if "put back on top" in x.get("text", ""))
            if not atk_done and decisions[j]["decision"].get("phase") != "pre_main":
                toks += [atk_tok(a) for a in attackers]
                atk_done = True
            for kind, ref, cost, name in rest_items(q, decisions[j].get("cast_order")):
                if kind in ("cast", "land", "cycle"):
                    if hand.get(name, 0) > 0:
                        hand[name] -= 1
                    elif kind != "cycle" and gy.get(name, 0) > 0:
                        gy[name] -= 1
                    elif drawn.get(name, 0) > 0 and name not in putback:
                        drawn[name] -= 1
                        continue        # an unknown draw: the human could not name it (class 3)
                    elif kind == "cycle":
                        continue
                    made.add(name)
                else:   # act: a permanent now, or one the rest makes
                    if not ((ref and int(ref) in bf) or bf_names.get(name, 0) > 0 or name in made):
                        continue
                    if ref and int(ref) not in bf:
                        ref = ""
                toks.append("rest=%s/%s/%s/%s" % (kind, ref, cost, name))
        if not atk_done:
            toks += [atk_tok(a) for a in attackers]
        d = dict(decisions[i])
        co = list(d.get("cast_order") or [])
        if SEARCH:
            # Arm PS (search-demand-report.md): no human rest; the commit asks the engine to state the rest from search
            # (rest=search, docs/design/search-informed-demand-2026-12-26.md). Only commits PR restates or that already
            # carry a "**" list, so no new pin form is synthesised where PR would not.
            if not toks and not (co and co[0] == "**"):
                continue
            toks = ["rest=search///engine"]
        if not toks:
            continue
        if not co or co[0] != "**":
            st = step_tokens(p)
            if st is None or (co and co[0] not in ("**",)):
                continue            # an older pin form, or a step with no simple token: not expressible here
            co = ["**"] + st
        d["cast_order"] = co + toks
        out[i] = d
        if REST_LOG is not None:
            REST_LOG[str(dec.get("main_ordinal"))] = toks
    return out


def census_plan(e):
    dec = e["decision"]
    ch = e.get("chosen")
    ch = ch[0] if isinstance(ch, list) and ch else ch
    if not isinstance(ch, int) or ch < 0:
        return None
    for p in dec.get("plans") or []:
        if p.get("index") == ch:
            return p
    return None


def load():
    M.load_module()
    prev = M.V.side_channel_args

    def sca(decisions, *a, **k):
        if ADD_REST and M.DROP_TURN is not None:
            decisions = add_rest(decisions)
        return prev(decisions, *a, **k)
    M.V.side_channel_args = sca


def do_task(task):
    global ADD_REST, REST_LOG
    if M.V is None:
        load()
    path = task[0]
    if task[1] is None:
        return M.do_task(task)
    t, mode = task[1], task[2]
    out = {"path": path, "deck": os.path.relpath(path, "references").split("/")[0], "task": t, "mode": mode}
    for arm, rest in (("p", False), ("pr", True)):
        ADD_REST, REST_LOG = rest, ({} if rest else None)
        probe = os.environ.get("PR_PROBE_OUT")   # debugging: the line payer's per-event lines of arm PR only
        if probe and rest:
            os.environ["MTG_LINEPAY_PROBE_OUT"] = probe
        try:
            r = M.walk(path, mode[0], mode[1], drop=t, stop_after=t, viewer_bound=len(mode) > 2)
        finally:
            ADD_REST = False
            os.environ.pop("MTG_LINEPAY_PROBE_OUT", None)
        out[arm] = {"kind": r["kind"], "detail": r["detail"], "stopped": r["stopped"], "secs": r["secs"],
                    "terminal": r["terminal"],
                    "frames": [f for f in r["frames"] if isinstance(f["turn"], int) and f["turn"] >= t]}
        if rest:
            out["rest"] = REST_LOG
        REST_LOG = None
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--threads", type=int, default=os.cpu_count())
    ap.add_argument("--only", nargs="*")
    ap.add_argument("--turn", type=int, nargs="*", help="only these turns' P/PR tasks (debugging)")
    ap.add_argument("--hmodes", help="a measure.py output whose h records give each reference's replay mode")
    a = ap.parse_args()
    os.chdir(ROOT)
    import glob
    load()
    refs = a.only or sorted(glob.glob("references/**/claude_s*_gi*.json", recursive=True))
    hmodes = {}
    if a.hmodes:
        for line in open(a.hmodes):
            try:
                d = json.loads(line)
            except Exception:
                continue
            if d.get("task") == "h" and d.get("mode"):
                hmodes[d["path"]] = tuple(d["mode"])
    tasks = []
    for p in refs:
        tasks.append((p, None))
        ref = json.load(open(p))
        tasks += [(p, t, hmodes.get(p, (False, False))) for t in M._turns_of(ref)[3]
                  if not a.turn or int(t) in a.turn]
    try:
        times = json.load(open(os.path.join("test", "logs", "viewer_protocol_ref_times.json")))
    except Exception:
        times = {}
    tasks.sort(key=lambda tk: -float(times.get(tk[0], 999)))
    print(f"[measure_rest] {len(tasks)} tasks over {len(refs)} references, {a.threads} workers", flush=True)
    t0 = time.monotonic()
    n = 0
    with open(a.out, "w") as fo, Pool(a.threads, maxtasksperchild=50) as pool:
        for res in pool.imap_unordered(do_task, tasks):
            fo.write(json.dumps(res) + "\n")
            fo.flush()
            n += 1
            if n % 200 == 0:
                print(f"[measure_rest] {n}/{len(tasks)} in {time.monotonic() - t0:.0f}s", flush=True)
    print(f"[measure_rest] DONE {n} in {time.monotonic() - t0:.0f}s", flush=True)


if __name__ == "__main__":
    main()
