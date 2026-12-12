#!/usr/bin/env python3
"""Session 8 convergence measurement: the mana completeness oracle (MTG_MANA_ORACLE=2) on every deck the
mana-clean ledger covers, augment off vs augd (MTG_MANA_SOLVER_AUGMENT=1, ext off), ONE pooled batch.
Per deck: the first N games of its latest ledger run's block (same seed / game index), N sized to a core budget.
    conv.py plan <name> [--budget S] [--nmax N]   -> manifest
    conv.py run <name> --bin B [--threads T]      -> filtered stderr + stdout
    conv.py tally <name>                          -> per deck / arm / class counts (json + md)
"""
import collections, json, os, re, subprocess, sys
ROOT = "/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a"
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import deck_registry  # noqa
import mana_oracle as mo  # noqa
S8 = "/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8"
ARMS = {"off": {"MTG_MANA_SOLVER_AUGMENT": False},
        "augd": {"MTG_MANA_SOLVER_AUGMENT": True, "MTG_MANA_SOLVER_AUGMENT_EXT": False}}
ISSUE = [c for c in mo.MISS if c != "DOMINATED-LIFE"] + ["ORACLE-GAP", "UNMODELED", "CAPPED", "CAPPED-DECISION"]
KEEP = 3000
COUNTER = re.compile(r"^\[mana-oracle\] (?P<cls>[A-Z-]+) seed=\d+ job=(?P<job>\S+)")


def attempts(od):
    """[(out, err, jobs finished in that attempt)] -- an err line counts only for a job its own attempt finished."""
    res = []
    for f in sorted(os.listdir(od)):
        if f.startswith("run.") and f.endswith(".out"):
            e = os.path.join(od, f[:-4] + ".err")
            fin = set()
            for ln in open(os.path.join(od, f), errors="replace"):
                m = re.match(r"(\S+): played=", ln)
                if m:
                    fin.add(m.group(1))
            res.append((os.path.join(od, f), e, fin))
    return res


def plan(name, budget, nmax):
    os.chdir(ROOT)
    st = json.load(open("test/mana_clean.json"))["decks"]
    decks = deck_registry.discover(os.path.join(ROOT, "decks"))
    jobs, meta = [], {}
    for k, e in sorted(st.items()):
        r = e["runs"][-1]
        d = decks[k]
        cpg = r["ms_on"] / r["games"] / 1000.0 * 1.3
        n = max(2, min(nmax, int(budget / cpg)))
        chunk = max(1, min(25, int(90 / cpg)))
        meta[k] = {"games": n, "game_index": r["game_index"], "seed": r["seed"], "cpg_s": round(cpg, 2),
                   "ledger_verdict": r["verdict"], "ledger_games": r["games"], "ledger_by_class": r["by_class"],
                   "deck": os.path.relpath(d.deck_file, ROOT)}
        for off in range(0, n, chunk):
            for arm, fl in ARMS.items():
                gi = r["game_index"] + off
                jobs.append({"name": "%s@%s__g%d" % (k, arm, gi), "deck": os.path.relpath(d.deck_file, ROOT),
                             "profile": os.path.relpath(d.profile, ROOT), "games": min(chunk, n - off),
                             "seed": r["seed"] + off, "game_index": gi, "flags": fl,
                             "_cost": cpg * min(chunk, n - off)})
    jobs.sort(key=lambda j: -j["_cost"])
    for j in jobs:
        del j["_cost"]
    od = os.path.join(S8, name)
    os.makedirs(od, exist_ok=True)
    json.dump({"jobs": jobs}, open(os.path.join(od, "manifest.json"), "w"), indent=1)
    json.dump(meta, open(os.path.join(od, "meta.json"), "w"), indent=1)
    print(len(jobs), "jobs", sum(m["games"] for m in meta.values()), "games/arm",
          round(sum(m["games"] * m["cpg_s"] for m in meta.values()) / 3600, 1), "core-h/arm")


def run(name, binary, threads):
    od = os.path.join(S8, name)
    env = dict(os.environ, MTG_MANA_ORACLE="2")
    whole = collections.Counter()
    with open(os.path.join(od, "run.out"), "w") as so, open(os.path.join(od, "run.err"), "w") as se:
        p = subprocess.Popen([binary, "--batch", os.path.join(od, "manifest.json"), "--threads", str(threads)],
                             stdout=so, stderr=subprocess.PIPE, env=env, cwd=ROOT, text=True, errors="replace",
                             bufsize=1)
        for ln in p.stderr:
            m = COUNTER.match(ln)
            if m and m.group("cls") != "DECISION":
                key = (m.group("job").split("__")[0], m.group("cls"))
                if m.group("cls") in ISSUE and whole[key] < KEEP:
                    whole[key] += 1
                    se.write(ln)
                else:
                    se.write("[mana-oracle] %s seed=0 job=%s\n" % (m.group("cls"), m.group("job")))
            elif m:
                continue
            else:
                se.write(ln)
        rc = p.wait()
    open(os.path.join(od, "DONE"), "w").write("rc=%d\n" % rc)


def resume(name, binary, threads):
    """Re-run the jobs an earlier attempt did not finish (run.out lines), interleaved by deck round-robin so no one
    memory-heavy deck fills the workers (c8 attempt 0 died at the RSS cap with 28 Melira Pod oracle games in flight).
    Earlier attempts' outputs are kept as run.<k>.out / run.<k>.err; tally reads every attempt."""
    od = os.path.join(S8, name)
    k = 0
    while os.path.exists(os.path.join(od, "run.%d.out" % k)):
        k += 1
    os.rename(os.path.join(od, "run.out"), os.path.join(od, "run.%d.out" % k))
    os.rename(os.path.join(od, "run.err"), os.path.join(od, "run.%d.err" % k))
    done = set()
    for i in range(k + 1):
        for ln in open(os.path.join(od, "run.%d.out" % i), errors="replace"):
            m = re.match(r"(\S+): played=", ln)
            if m:
                done.add(m.group(1))
    jobs = json.load(open(os.path.join(od, "manifest.json")))["jobs"]
    todo = [j for j in jobs if j["name"] not in done]
    by = collections.defaultdict(list)
    for j in todo:
        by[j["name"].split("@")[0]].append(j)
    order = []
    while any(by.values()):
        for d in sorted(by):
            if by[d]:
                order.append(by[d].pop(0))
    json.dump({"jobs": order}, open(os.path.join(od, "manifest.json"), "w"), indent=1)
    json.dump({"jobs": jobs}, open(os.path.join(od, "manifest.all.json"), "w"), indent=1)
    print(len(order), "jobs left of", len(jobs))
    run(name, binary, threads)


def tally(name):
    od = os.path.join(S8, name)
    meta = json.load(open(os.path.join(od, "meta.json")))
    cnt = collections.defaultdict(collections.Counter)
    for _o, e, fin in attempts(od):
      for ln in open(e, errors="replace"):
        m = COUNTER.match(ln)
        if m and m.group("job") in fin:
            cnt[m.group("job").split("__")[0]][m.group("cls")] += 1
    played = collections.Counter()
    outs = sorted(f for f in os.listdir(od) if f.startswith("run.") and f.endswith(".out"))
    for ln in (l for f in outs for l in open(os.path.join(od, f), errors="replace")):
        m = re.match(r"(\S+): played=(\d+) .* ms=(\d+)", ln)
        if m:
            played[m.group(1).split("__")[0]] += int(m.group(2))
    out = {}
    for k, mt in meta.items():
        out[k] = {"games": mt["games"], "ledger": mt["ledger_verdict"]}
        for arm in ARMS:
            c = cnt.get("%s@%s" % (k, arm), {})
            out[k][arm] = {"played": played["%s@%s" % (k, arm)], "issues": sum(v for x, v in c.items() if x in ISSUE),
                           "by_class": {x: v for x, v in c.items() if x in ISSUE}}
    json.dump(out, open(os.path.join(od, "tally.json"), "w"), indent=1)
    cl = {a: sum(1 for v in out.values() if v[a]["issues"] == 0 and v[a]["played"] == v["games"]) for a in ARMS}
    print("clean (on the sample):", cl)
    for k, v in sorted(out.items()):
        if v["off"]["issues"] or v["augd"]["issues"]:
            print(k, v["games"], "off", v["off"]["issues"], v["off"]["by_class"], "| augd", v["augd"]["issues"],
                  v["augd"]["by_class"])


def _main():
    a = sys.argv[1:]
    if a[0] == "plan":
        plan(a[1], float(a[a.index("--budget") + 1]) if "--budget" in a else 6000,
             int(a[a.index("--nmax") + 1]) if "--nmax" in a else 500)
    elif a[0] == "run":
        run(a[1], a[a.index("--bin") + 1], int(a[a.index("--threads") + 1]) if "--threads" in a else os.cpu_count())
    elif a[0] == "tally":
        tally(a[1])
    elif a[0] == "resume":
        resume(a[1], a[a.index("--bin") + 1], int(a[a.index("--threads") + 1]) if "--threads" in a else os.cpu_count())
    elif a[0] == "sigs":
        sigs(a[1])


def sigs(name, out_name="sigs.json"):
    """Per deck / arm / class: normalised plan signature counts of the whole ISSUE lines kept (KEEP per class)."""
    od = os.path.join(S8, name)
    LINE = re.compile(r"^\[mana-oracle\] (?P<cls>[A-Z-]+) seed=\d+ job=(?P<job>\S+) gi=-?\d+ T(?P<t>\d+) m\d plan=\{(?P<plan>.*?)\} \| (?P<det>.*)$")
    out = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
    for _o, e, fin in attempts(od):
      for ln in open(e, errors="replace"):
        m = LINE.match(ln)
        if not m or m.group("job") not in fin:
            continue
        deck_arm = m.group("job").split("__")[0]
        plan = mo.norm(m.group("plan"))
        out[deck_arm][m.group("cls")][plan] += 1
    json.dump(out, open(os.path.join(od, out_name), "w"), indent=0)


if __name__ == "__main__":
    _main()
