#!/usr/bin/env python3
"""THE MANA-SOLVER SPIKE'S DRIVER AND REPORT (H7 of docs/design/unified-mana-payment-solver.md §9.1).

Runs a payment prototype (an IPaySolver registered in src/ai/manasolve/SolverList.cpp) in the shadow of today's
engine on the spike corpus (test/mana_spike_corpus.json, H8) and writes the §9.3 report. Each arm is ONE pooled
`mtg --batch` over every deck of the run (never a loop of small runs); the arms differ only in environment.

    python3 scripts/mana_shadow.py --solver engine --selftest            # the harness self-test (null prototype)
    python3 scripts/mana_shadow.py --solver replay --decks sea,jumbo     # prototype D, oracle + site shadows
    python3 scripts/mana_shadow.py --solver resource --mode site --games 200
    python3 scripts/mana_shadow.py --solver replay --known-misses        # the corpus's known-miss repros first

ARMS (every arm plays the same jobs; the play digests of all of them must be identical -- nothing may move play):
  oracle   MTG_MANA_ORACLE=2 + MTG_MANA_SHADOW=<solver>             H2: every audited plan, engine vs oracle vs solver
  site     MTG_MANA_SHADOW=<solver> + MTG_MANA_SHADOW_SAMPLE=<n> + MTG_PAY_SITE_STATS=1, oracle OFF
                                                                     H3: sampled calls at each site; H5: site CPU
  plain    nothing                                                   the identity baseline
  oracle-only  MTG_MANA_ORACLE=2 (only with --selftest)              oracle on, shadow off: the shadow moves nothing
Output: logs/mana_shadow/<name>/report.md (+ shadow.jsonl, sites.jsonl); scratch on build/scratch/mana-shadow/<name>/.
Exit: 0 ok; 1 the self-test failed (disagreement); 2 the run failed or play moved.
"""
import argparse
import collections
import datetime
import json
import os
import re
import statistics
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
from engine_bin import engine_bin  # noqa: E402

DIGEST = re.compile(r"^(?P<job>[^:\s]+): played=(?P<played>\d+) avg=(?P<avg>[0-9.]+) digest=(?P<digest>[0-9a-f]+)")
SHADOW = re.compile(r"^\[mana-shadow\] (?P<json>\{.*\})$")
PAYSITE = re.compile(r"^\[pay-site\] job=(?P<job>\S+) gi=(?P<gi>-?\d+) seed=(?P<seed>\d+) game_ns=(?P<game>-?\d+) "
                     r"shadow_ns=(?P<shadow>-?\d+) (?P<rest>.*)$")
DECISION = re.compile(r"^\[mana-oracle\] DECISION seed=\d+ job=(?P<job>\S+) ")
SITES = ["gate", "consider", "spwf", "sps", "ops", "apco", "tfcs"]
ALIASES = {"sea": "Sea Creatures", "jumbo": "Jumbo Cactuar", "niv": "NivMizzetCombo", "elves": "Elves",
           "edf": "Eldrazi Displacer Flicker", "aa": "Accomplished Alchemist"}


def slug(name):
    return re.sub(r"[^A-Za-z0-9]+", "", name)


def run_batch(mtg, manifest, env_extra, out_path, err_path, threads):
    env = dict(os.environ)
    for k in ("MTG_MANA_ORACLE", "MTG_MANA_SHADOW", "MTG_PAY_SITE_STATS", "MTG_MANA_SHADOW_SAMPLE"):
        env.pop(k, None)
    env.update(env_extra)
    with open(out_path, "w") as so, open(err_path, "w") as se:
        return subprocess.run([mtg, "--batch", manifest, "--threads", str(threads)], stdout=so, stderr=se,
                              env=env, cwd=ROOT).returncode


def digests(path):
    out = {}
    for ln in open(path, errors="replace"):
        m = DIGEST.match(ln.strip())
        if m:
            out[m.group("job")] = (m.group("played"), m.group("avg"), m.group("digest"))
    return out


def pct(v, q):
    if not v:
        return 0
    v = sorted(v)
    return v[min(len(v) - 1, int(q * (len(v) - 1) + 0.5))]


def fmt_ns(ns):
    if ns >= 1e9:
        return "%.2fs" % (ns / 1e9)
    if ns >= 1e6:
        return "%.2fms" % (ns / 1e6)
    if ns >= 1e3:
        return "%.1fus" % (ns / 1e3)
    return "%dns" % ns


def table(head, rows):
    out = ["| " + " | ".join(head) + " |", "|" + "|".join("---" for _ in head) + "|"]
    for r in rows:
        out.append("| " + " | ".join(str(x) for x in r) + " |")
    return "\n".join(out) + "\n"


def read_records(err_path, job_deck, job_gi0):
    """[mana-shadow] JSON lines -> records, with the deck and the GLOBAL game index."""
    recs, pays, decisions = [], [], collections.Counter()
    for ln in open(err_path, errors="replace"):
        ln = ln.rstrip("\n")
        m = SHADOW.match(ln)
        if m:
            try:
                r = json.loads(m.group("json"))
            except ValueError:
                continue
            r["deck"] = job_deck.get(r["job"], r["job"])
            r["ggi"] = r["gi"] + job_gi0.get(r["job"], 0)
            recs.append(r)
            continue
        m = PAYSITE.match(ln)
        if m:
            d = {"job": m.group("job"), "deck": job_deck.get(m.group("job"), m.group("job")),
                 "game_ns": int(m.group("game")), "shadow_ns": int(m.group("shadow")), "sites": {}}
            for tok in m.group("rest").split():
                k, _, v = tok.partition("=")
                if k not in SITES:  # cost-mode solver_* fields have five values, not the site's three
                    continue
                calls, outer, ns = (int(x) for x in v.split("/"))
                d["sites"][k] = (calls, outer, ns)
            pays.append(d)
            continue
        m = DECISION.match(ln)
        if m:
            decisions[job_deck.get(m.group("job"), m.group("job"))] += 1
    return recs, pays, decisions


def repro(r, deck_of, solver, oracle=True):
    d = deck_of[r["deck"]]
    env = ("MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_ONLY_TURN=%d " % r["T"]) if oracle else "MTG_MANA_SHADOW_SAMPLE=1 "
    return ("%sMTG_MANA_SHADOW=%s build/Release/mtg '%s' --profile '%s' --games 1 --seed %d --game-index %d"
            % (env, solver, d["deck_file"], d["profile"], r["seed"], r["ggi"]))


def oracle_section(recs, deck_of, solver, top):
    """§9.3 items 1-4 and 7 from the H2 records."""
    out = []
    o = [r for r in recs if r["k"] == "oracle"]
    if not o:
        return "_No oracle-shadow records._\n", {}
    by_deck = collections.defaultdict(list)
    for r in o:
        by_deck[r["deck"]].append(r)
    selftest = {}
    # 1. Confusion against the oracle.
    out.append("### 1. Confusion against the oracle\n\n"
               "Menu plans: `pays` = a clean realisation in the plan's own order; `pays-order` = only another order pays "
               "(APPLY-DROP-ORDER); `refuses` = no payment of this order realises it. Gate-rejected plans: `pays-new` = "
               "ENUM-GAP; `no-new` = no payable new option (unpayable, or the menu already reaches it). `none` = no "
               "oracle verdict (CAPPED / UNMODELED / CAPPED-DECISION / HIDDEN-INFO / partial).\n\n")
    ocols = ["pays", "pays-order", "refuses", "pays-new", "no-new", "none"]
    rows = []
    for deck in sorted(by_deck):
        c = collections.Counter((r["v"], r["oracle"]) for r in by_deck[deck])
        for v in ("payable", "unpayable", "unmodeled", "capped"):
            if any(c[(v, x)] for x in ocols):
                rows.append([deck, v] + [c[(v, x)] for x in ocols])
    out.append(table(["deck", "solver says"] + ["oracle " + x for x in ocols], rows) + "\n")
    # 2. Agreement with today's engine.
    out.append("### 2. Agreement with today's engine (H2)\n\n"
               "`engine` = the engine's own apply realises every action (a gate-rejected plan is applied by the shadow). "
               "A plan the solver refuses that the engine pays is a solver DEFECT (the engine's payment is a "
               "certificate); one it pays that the engine drops is a candidate gain, counted with its certificate check.\n\n")
    rows = []
    for deck in sorted(by_deck):
        rs = by_deck[deck]
        comparable = [r for r in rs if r["v"] in ("payable", "unpayable")]
        agree = sum(1 for r in comparable if (r["v"] == "payable") == (r["engine"] == 1))
        gain = [r for r in rs if r["v"] == "payable" and r["engine"] == 0]
        gain_ok = sum(1 for r in gain if r.get("cert") == "pass")
        defect = sum(1 for r in rs if r["v"] == "unpayable" and r["engine"] == 1)
        unm = sum(1 for r in rs if r["v"] in ("unmodeled", "capped"))
        rows.append([deck, len(rs), "%d/%d (%.2f%%)" % (agree, len(comparable), 100.0 * agree / max(1, len(comparable))),
                     "%d (%d cert pass)" % (len(gain), gain_ok), defect, unm])
        selftest[deck] = (agree, len(comparable))
    out.append(table(["deck", "plans", "agree with engine", "pays, engine drops", "refuses, engine pays (defect)",
                      "unmodeled/capped"], rows) + "\n")
    # 3. Certificate soundness.
    out.append("### 3. Certificate soundness (H4)\n\n`cert` = the solver's certificate replayed by the engine; "
               "`ocert` = the ORACLE's own clean script through the same checker (H4's self-check). A shape-only "
               "failure (a per-step certificate mapped to the wrong number of payments) is listed apart from a false "
               "payable.\n\n")
    rows = []
    for deck in sorted(by_deck):
        rs = by_deck[deck]
        cc = collections.Counter(r.get("cert", "-") for r in rs if r["v"] == "payable")
        shape = sum(1 for r in rs if r.get("cert_shape") == 1)
        false_pay = sum(1 for r in rs if r["v"] == "payable" and r.get("cert") not in ("pass", "-", None)
                        and r.get("cert_shape") != 1)
        oc = collections.Counter(r.get("ocert", "-") for r in rs if r.get("ocert", "-") != "-")
        rows.append([deck, " ".join("%s=%d" % kv for kv in sorted(cc.items())), false_pay, shape,
                     " ".join("%s=%d" % kv for kv in sorted(oc.items())) or "-"])
    out.append(table(["deck", "cert results (payable verdicts)", "FALSE PAYABLE", "shape-only", "oracle scripts"], rows))
    fp = [r for r in o if r["v"] == "payable" and r.get("cert") not in ("pass", "-", None) and r.get("cert_shape") != 1]
    if fp:
        sig = collections.Counter((r["deck"], r["cert"], r.get("cert_why", "")[:80]) for r in fp)
        out.append("\nFalse payables by failing reason:\n\n" + table(["deck", "result", "why", "count"],
                   [[d, c, w, n] for (d, c, w), n in sig.most_common(top)]))
    # 4. Residuals grouped by signature.
    out.append("\n### 4. Residual misses, grouped by signature\n\n"
               "A residual is a plan the oracle or the engine pays that the solver refuses or does not model, or a "
               "payable verdict whose certificate fails. Signature = category + solver verdict + failing card / "
               "UNMODELED reason + the line's cards. Each row has one repro.\n\n")
    res = collections.defaultdict(list)
    for r in o:
        cat = None
        payer = r["oracle"] in ("pays", "pays-order", "pays-new") or r["engine"] == 1
        if r["v"] in ("unpayable", "unmodeled", "capped") and payer:
            cat = "refused:" + ("oracle" if r["oracle"].startswith("pays") else "engine")
        elif r["v"] == "payable" and r.get("cert") not in ("pass", "-", None):
            cat = "false-payable" if r.get("cert_shape") != 1 else "cert-shape"
        if cat is None:
            continue
        why = r.get("fail_card") or r.get("why") or r.get("cert_why", "")
        lines = "+".join(sorted(r["steps"].split("|")))
        res[(r["deck"], cat, r["v"], why[:70], lines[:90])].append(r)
    rows = []
    for key, rs in sorted(res.items(), key=lambda kv: -len(kv[1]))[: top * 4]:
        rows.append(list(key) + [len(rs), "`%s`" % repro(rs[0], deck_of, solver)])
    out.append(table(["deck", "category", "solver", "fail card / reason", "line", "count", "repro"], rows) if rows
               else "_None._\n")
    # UNMODELED reasons.
    um = collections.Counter((r["deck"], r.get("why", "")) for r in o if r["v"] == "unmodeled")
    if um:
        out.append("\nUNMODELED reasons:\n\n" + table(["deck", "reason", "count"],
                   [[d, w, n] for (d, w), n in um.most_common(top * 2)]))
    return "".join(out), selftest


def uses_section(recs, game_share):
    """§9.3 item 7: every extra-search site, from Verdict::stats.uses."""
    tally = collections.defaultdict(lambda: {"queries": 0, "fires": 0, "leaves": [], "ns": 0})
    total_ns = sum(r["ns"] for r in recs)
    nq = len(recs)
    for r in recs:
        for u in r.get("uses", []):
            t = tally[u["kind"]]
            t["queries"] += 1
            t["fires"] += u["fires"]
            t["leaves"].append(u["leaves"])
            t["ns"] += u["ns"]
    if not tally:
        return "_No extra-search uses reported (Verdict::stats.uses is empty)._\n"
    rows = []
    for k, t in sorted(tally.items(), key=lambda kv: -kv[1]["ns"]):
        share = t["ns"] / max(1, total_ns)
        rows.append([k, "%d (%.1f%% of queries)" % (t["queries"], 100.0 * t["queries"] / max(1, nq)),
                     "%.2f" % (t["fires"] / max(1, nq)), "%d / %d / %d" % (statistics.median(t["leaves"]),
                     pct(t["leaves"], 0.99), max(t["leaves"])), "%.1f%%" % (100 * share),
                     ("%.2f%%" % (100 * share * game_share)) if game_share is not None else "-"])
    return table(["site / choice point", "queries using it", "fires per query", "leaves median / p99 / max",
                  "share of solve time", "est. share of game CPU"], rows)


def site_section(recs, pays, top):
    """H3 agreement per site, H5 cost per site, and the whole-game CPU estimate."""
    out = []
    s = [r for r in recs if r["k"] == "site"]
    selftest = {}
    if s:
        out.append("### Site shadow (H3): agreement with each site\n\n")
        rows = []
        per = collections.defaultdict(list)
        for r in s:
            per[(r["deck"], r["site"])].append(r)
        for (deck, site), rs in sorted(per.items()):
            comp = [r for r in rs if r["agree"] >= 0]
            agree = sum(r["agree"] for r in comp)
            oc = [r for r in rs if r["order_agree"] >= 0]
            pns = [r["ns"] for r in rs]
            ens = [r["eng_ns"] for r in rs if r["eng_ns"] > 0]
            rows.append([deck, site, len(rs), "%d/%d (%.2f%%)" % (agree, len(comp), 100.0 * agree / max(1, len(comp))),
                         sum(1 for r in comp if r["agree"] == 0 and r["v"] == "payable"),
                         sum(1 for r in comp if r["agree"] == 0 and r["v"] == "unpayable"),
                         len(rs) - len(comp),
                         sum(1 for r in rs if r.get("site_says", r["engine"]) == 1 and r["engine"] == 0),
                         sum(1 for r in rs if r.get("prov", 0) == 1),
                         sum(1 for r in rs if r.get("land", 0) > 0),
                         ("%d/%d" % (sum(r["order_agree"] for r in oc), len(oc))) if oc else "-",
                         "%s / %s / %s" % (fmt_ns(statistics.median(pns)), fmt_ns(pct(pns, 0.99)), fmt_ns(max(pns))),
                         ("%s / %s" % (fmt_ns(statistics.median(ens)), fmt_ns(pct(ens, 0.99)))) if ens else "-"])
            selftest[(deck, site)] = (agree, len(comp), sum(r["order_agree"] for r in oc), len(oc))
        out.append(table(["deck", "site", "samples", "agree", "solver pays, engine refuses", "solver refuses, engine pays",
                          "unmodeled/capped", "site admits, engine drops", "provisional admits", "plan land played",
                          "order agree", "solver ns median/p99/max", "site ns median/p99"], rows))
        out.append("\n`engine` = the engine's FINAL verdict on the sampled line: a reject is final; an admit at `gate` / "
                   "`consider` / `apco` (a bound, a deferred check, an order decider) counts as engine-paid only when "
                   "the deferred check passes (`consider`, MTG_SOLVE_AURA_PAYER_DEFER / _RESCUE_DEFER: the "
                   "`provisional admits`) and the engine's own apply realises every action (Apco: in the order it "
                   "chose). `site admits, engine drops` counts the admits that failed either. `plan land played`: "
                   "`consider` lines asked on the board with the undecided plan's greedy pre-combat drop, the board the "
                   "apply pays them on.\n")
        dis = [r for r in s if r["agree"] == 0 or r["order_agree"] == 0]
        if dis:
            sig = collections.Counter((r["deck"], r["site"], r["v"], r.get("fail_card") or r.get("why", ""),
                                       "+".join(sorted(r["steps"].split("|")))[:80]) for r in dis)
            out.append("\nDisagreements by signature:\n\n" + table(["deck", "site", "solver", "fail / reason", "line", "count"],
                       [list(k) + [n] for k, n in sig.most_common(top * 2)]))
    est = {}
    if pays:
        out.append("\n### Site CPU (H5) and the estimated whole-game CPU change\n\n"
                   "Thread-CPU per game, each site's time attributed to the OUTERMOST site active (sites nest, so the "
                   "columns add up without double counting). Estimate = game CPU - sum(site time) + sum(outer calls x "
                   "the solver's median ns at that site, from the H3 samples). Shadow work is excluded from both.\n\n")
        per = collections.defaultdict(list)
        for p in pays:
            per[p["deck"]].append(p)
        med = collections.defaultdict(dict)
        for r in s:
            med[r["deck"]].setdefault(r["site"], []).append(r["ns"])
        rows = []
        for deck, ps in sorted(per.items()):
            g = sum(p["game_ns"] for p in ps)
            n = len(ps)
            cells, site_ns, proto_ns, missing = [], 0, 0, []
            for site in SITES:
                outer = sum(p["sites"].get(site, (0, 0, 0))[1] for p in ps)
                ns = sum(p["sites"].get(site, (0, 0, 0))[2] for p in ps)
                site_ns += ns
                m = med[deck].get(site)
                if m:
                    proto_ns += outer * statistics.median(m)
                elif outer:
                    missing.append(site)
                cells.append("%.1f%% (%d)" % (100.0 * ns / max(1, g), outer // max(1, n)))
            new = g - site_ns + proto_ns
            est[deck] = (g / max(1, n), site_ns / max(1, g), new / max(1, g) - 1)
            rows.append([deck, n, fmt_ns(g / max(1, n))] + cells +
                        ["%+.1f%%%s" % (100.0 * (new / max(1, g) - 1), (" (no samples: %s)" % ",".join(missing)) if missing else "")])
        out.append(table(["deck", "games", "CPU/game"] + ["%s %% (outer calls/game)" % x for x in SITES]
                         + ["est. CPU change"], rows))
    return "".join(out), selftest, est


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--solver", required=True, help="the registered solver name (MTG_MANA_SHADOW)")
    ap.add_argument("--decks", default="", help="comma list of corpus decks or aliases (sea,jumbo,niv,elves,edf,aa); "
                                                "default: every corpus deck")
    ap.add_argument("--games", type=int, default=0, help="games per deck (default: the corpus's games_per_pass)")
    ap.add_argument("--game-index", type=int, default=-1, help="first game index (default: the corpus block); "
                                                                "seed = 30000000 + game index")
    ap.add_argument("--mode", choices=["oracle", "site", "both"], default="both")
    ap.add_argument("--sample", type=int, default=64, help="MTG_MANA_SHADOW_SAMPLE for the site arm")
    ap.add_argument("--selftest", action="store_true", help="the harness self-test: every arm incl. oracle-only, and "
                                                            "100%% agreement required (use with --solver engine)")
    ap.add_argument("--known-misses", action="store_true", help="first run the corpus's known-miss repros (one batch)")
    ap.add_argument("--no-identity", action="store_true", help="skip the plain arm (no play-identity check)")
    ap.add_argument("--corpus", default=os.path.join(ROOT, "test", "mana_spike_corpus.json"))
    ap.add_argument("--threads", type=int, default=os.cpu_count() or 8)
    ap.add_argument("--name", default=None)
    ap.add_argument("--bin", default=None, help="engine binary (default: engine_bin; copy it into build/scratch for long runs)")
    ap.add_argument("--top", type=int, default=12)
    ap.add_argument("--extra-env", action="append", default=[], help="KEY=VALUE for the shadow arms (repeatable)")
    args = ap.parse_args()

    corpus = json.load(open(args.corpus))
    seed_base = corpus.get("seed_base", 30000000)
    want = [ALIASES.get(x.strip(), x.strip()) for x in args.decks.split(",") if x.strip()]
    decks = [d for d in corpus["decks"] if not want or d["deck"] in want]
    if want and len(decks) != len(want):
        sys.exit("mana_shadow: unknown deck in %s (corpus: %s)" % (want, ", ".join(d["deck"] for d in corpus["decks"])))
    name = args.name or "%s-%s" % (args.solver, datetime.datetime.now().strftime("%Y%m%d-%H%M%S"))
    out_dir = os.path.join(ROOT, "logs", "mana_shadow", name)
    scratch = os.path.join(ROOT, "build", "scratch", "mana-shadow", name)
    os.makedirs(out_dir, exist_ok=True)
    os.makedirs(scratch, exist_ok=True)
    mtg = args.bin or engine_bin("mtg")
    extra = dict(kv.split("=", 1) for kv in args.extra_env)
    deck_of = {d["deck"]: d for d in corpus["decks"]}

    def manifest(jobs, tag):
        path = os.path.join(scratch, "manifest-%s.json" % tag)
        json.dump({"jobs": jobs}, open(path, "w"), indent=1)
        return path

    report = ["# Mana-solver shadow: `%s` (%s)\n\n" % (args.solver, name)]
    rc_total = 0

    # ---- known misses (one pooled batch of single-game jobs) ----
    if args.known_misses:
        km = [k for k in corpus.get("known_misses", []) if not want or k["deck"] in want]
        jobs, kjob = [], {}
        for i, k in enumerate(km):
            d = deck_of[k["deck"]]
            jn = "km%03d-%s" % (i, slug(k["deck"]))
            jobs.append({"name": jn, "deck": d["deck_file"], "profile": d["profile"], "games": 1,
                         "seed": k["seed"], "game_index": k["game_index"]})
            kjob[jn] = k
        if jobs:
            env = {"MTG_MANA_ORACLE": "2", "MTG_MANA_SHADOW": args.solver}
            env.update(extra)
            ep = os.path.join(scratch, "km.err")
            rc = run_batch(mtg, manifest(jobs, "km"), env, os.path.join(scratch, "km.out"), ep, args.threads)
            recs, _, _ = read_records(ep, {j: kjob[j]["deck"] for j in kjob}, {j: 0 for j in kjob})
            rows = []
            for jn, k in kjob.items():
                at = [r for r in recs if r["job"] == jn and r["k"] == "oracle" and r["T"] == k["turn"]]
                hit = [r for r in at if r["oracle"] in ("pays", "pays-order", "pays-new") and r["v"] != "payable"]
                still = [r for r in at if r["oracle"] in ("pays-order", "pays-new") or
                         (r["oracle"] == "pays" and r["engine"] == 0)]
                rows.append([k["deck"], k["seed"], k["turn"], k.get("class", ""), "yes" if still else "no (gone at HEAD)",
                             len(at), sum(1 for r in at if r["v"] == "payable"), len(hit)])
            report.append("## Known misses (corpus repros, rc=%d)\n\n" % rc + table(
                ["deck", "seed", "T", "class then", "still a miss at HEAD", "plans at T", "solver pays",
                 "solver refuses an oracle-paid plan"], rows) + "\n")
            rc_total |= 2 if rc != 0 else 0

    # ---- the main jobs ----
    jobs = []
    for d in decks:
        gi0 = d["game_index_start"] if args.game_index < 0 else args.game_index
        jobs.append({"name": slug(d["deck"]), "deck": d["deck_file"], "profile": d["profile"],
                     "games": args.games or d["games_per_pass"], "seed": seed_base + gi0, "game_index": gi0})
    job_deck = {j["name"]: d["deck"] for j, d in zip(jobs, decks)}
    job_gi0 = {j["name"]: j["game_index"] for j in jobs}
    mpath = manifest(jobs, "main")
    arms = []
    if args.mode in ("oracle", "both"):
        arms.append(("oracle", dict({"MTG_MANA_ORACLE": "2", "MTG_MANA_SHADOW": args.solver}, **extra)))
    if args.mode in ("site", "both"):
        arms.append(("site", dict({"MTG_MANA_SHADOW": args.solver, "MTG_MANA_SHADOW_SAMPLE": str(args.sample),
                                   "MTG_PAY_SITE_STATS": "1"}, **extra)))
    if args.selftest and args.mode in ("oracle", "both"):
        arms.append(("oracle-only", {"MTG_MANA_ORACLE": "2"}))
    if not args.no_identity:
        arms.append(("plain", {}))
    dig, rcs = {}, {}
    for arm, env in arms:
        print("mana_shadow: arm %s: %d jobs, %s" % (arm, len(jobs), " ".join("%s=%s" % kv for kv in env.items())),
              file=sys.stderr)
        rcs[arm] = run_batch(mtg, mpath, env, os.path.join(scratch, arm + ".out"), os.path.join(scratch, arm + ".err"),
                             args.threads)
        dig[arm] = digests(os.path.join(scratch, arm + ".out"))
    base = next(iter(dig.values())) if dig else {}
    moved = sorted({a for a, d in dig.items() if d != base or len(d) != len(jobs)})
    identity = not moved
    report.append("%d decks, %s; binary `%s`; solver `%s`; arms: %s.\n\n" % (
        len(jobs), ", ".join("%s %d games from gi %d" % (job_deck[j["name"]], j["games"], j["game_index"]) for j in jobs),
        os.path.relpath(mtg, ROOT) if mtg.startswith(ROOT) else mtg, args.solver,
        ", ".join("%s (rc %d)" % (a, rcs[a]) for a, _ in arms)))
    report.append("**Play identity across arms: %s**%s\n\n" % ("IDENTICAL" if identity else "MOVED",
                  "" if identity else " -- arms differing from `%s`: %s" % (arms[0][0], ", ".join(moved))))
    for arm in dig:
        report.append("- `%s`: %s\n" % (arm, "; ".join("%s %s/%s %s" % (j, *dig[arm].get(j, ("-", "-", "-"))) for j in sorted(job_deck))))
    report.append("\n")

    all_recs, ok = [], identity
    if "oracle" in dig:
        recs, _, decisions = read_records(os.path.join(scratch, "oracle.err"), job_deck, job_gi0)
        all_recs += recs
        report.append("## Oracle shadow (H2)\n\nDecisions audited: %s. Records: %d.\n\n" % (
            ", ".join("%s %d" % kv for kv in sorted(decisions.items())) or "0", sum(1 for r in recs if r["k"] == "oracle")))
        text, st = oracle_section(recs, deck_of, args.solver, args.top)
        report.append(text)
        if args.selftest:
            for deck, (a, n) in st.items():
                if a != n:
                    ok = False
                    report.append("\n**SELF-TEST FAIL (H2)**: %s agrees on %d/%d plans.\n" % (deck, a, n))
            unm = sum(1 for r in recs if r["k"] == "oracle" and r["v"] not in ("payable", "unpayable"))
            if unm:
                ok = False
                report.append("\n**SELF-TEST FAIL (H2)**: %d plans got no comparable verdict.\n" % unm)
    site_recs, pays = [], []
    if "site" in dig:
        site_recs, pays, _ = read_records(os.path.join(scratch, "site.err"), job_deck, job_gi0)
        all_recs += site_recs
        text, st, est = site_section(site_recs, pays, args.top)
        report.append("\n## Sites (H3, H5)\n\nSample: every %d-th call per site and thread.\n\n" % args.sample + text)
        if args.selftest:
            for (deck, site), (a, n, oa, on) in st.items():
                if a != n or oa != on:
                    ok = False
                    report.append("\n**SELF-TEST FAIL (H3)**: %s %s agrees %d/%d, order %d/%d.\n" % (deck, site, a, n, oa, on))
    # Cost (§9.3 item 6) and extra search (item 7).
    if all_recs:
        report.append("\n## Cost (solver per call)\n\n")
        per = collections.defaultdict(list)
        for r in all_recs:
            per[(r["deck"], r["k"] + ":" + r["site"])].append(r)
        rows = []
        for (deck, site), rs in sorted(per.items()):
            ns = [r["ns"] for r in rs]
            lv = [r["leaves"] for r in rs]
            rows.append([deck, site, len(rs), fmt_ns(statistics.median(ns)), fmt_ns(pct(ns, 0.99)), fmt_ns(max(ns)),
                         "%d / %d / %d" % (statistics.median(lv), pct(lv, 0.99), max(lv)),
                         "%.1f%%" % (100.0 * sum(r["memo"] for r in rs) / len(rs))])
        report.append(table(["deck", "site", "queries", "ns median", "p99", "max", "leaves median/p99/max", "memo hit"], rows))
        gshare = None
        if pays and site_recs:
            g = sum(p["game_ns"] for p in pays)
            sn = sum(r["ns"] for r in site_recs)
            # solver time per game if it replaced every site (from the estimate) as a share of game CPU
            tot_outer = collections.Counter()
            for p in pays:
                for s_, v in p["sites"].items():
                    tot_outer[s_] += v[1]
            per_site = collections.defaultdict(list)
            for r in site_recs:
                per_site[r["site"]].append(r["ns"])
            proto = sum(tot_outer[s_] * statistics.median(v) for s_, v in per_site.items())
            gshare = proto / max(1, g)
            _ = sn
        report.append("\n## Extra search, for the USER's review (§9.3 item 7)\n\n" + uses_section(all_recs, gshare))
    report.append("\n**Self-test: %s**\n" % ("PASS" if ok else "FAIL") if args.selftest else "")
    with open(os.path.join(out_dir, "shadow.jsonl"), "w") as f:
        for r in all_recs:
            f.write(json.dumps(r) + "\n")
    with open(os.path.join(out_dir, "sites.jsonl"), "w") as f:
        for p in pays:
            f.write(json.dumps(p) + "\n")
    open(os.path.join(out_dir, "report.md"), "w").write("".join(report))
    print("mana_shadow: identity=%s%s -> %s" % (identity, (" selftest=%s" % ("PASS" if ok else "FAIL")) if args.selftest else "",
          os.path.relpath(os.path.join(out_dir, "report.md"), ROOT)), file=sys.stderr)
    if any(rc != 0 for rc in rcs.values()) or not identity or rc_total:
        return 2
    return 0 if (ok or not args.selftest) else 1


if __name__ == "__main__":
    sys.exit(main())
