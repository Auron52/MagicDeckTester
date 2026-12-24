#!/usr/bin/env python3
"""Step-0 probe x mana oracle: pair the probe's hook-A events on the oracle's own engine applies (ctx=oracle) with
the oracle's verdict on the same plan.

    python3 logs/line-payer/oracle_xcheck.py <oracle.err> <probe.jsonl>

A pair: same job / gi / turn / phase, the probe's dropped cast named in the oracle's "engine dropped [...]" detail,
and every probe line card in the oracle's plan text. Prints probe outcome x oracle class, and examples of the
classes that matter (APPLY-DROP / APPLY-DROP-ORDER the probe did not realise; PHANTOM it did).
"""
import collections
import json
import re
import sys

LINE = re.compile(r"^\[mana-oracle\] (?P<cls>[A-Z-]+) seed=(?P<seed>\d+) job=(?P<job>\S+) gi=(?P<gi>-?\d+) "
                  r"T(?P<turn>\d+) m(?P<phase>\d) plan=\{(?P<plan>.*?)\} \| (?P<detail>.*)$")
DROPCLS = {"APPLY-DROP", "APPLY-DROP-ORDER", "PHANTOM", "DROP-COVERED", "CONTINUATION-DIFFERS", "UNMODELED", "CAPPED",
           "CAPPED-DECISION", "ORACLE-GAP"}


def XMatches(x, plan):
    """An X spell pairs only with the oracle plan that casts it at the SAME X ("Exsanguinate(x7)"): the oracle judges
    each X as its own plan, so a sibling plan with a smaller X must not pair (step-1a report, shades gi13). Probe events
    recorded before the probe logged X ("x" absent) pair as before."""
    if "x" not in x:
        return True
    xs = re.findall(re.escape(x["card"]) + r"\(x(\d+)\)", plan)
    return not xs or str(x["x"]) in xs


def main():
    flags = collections.defaultdict(list)
    for ln in open(sys.argv[1], errors="replace"):
        m = LINE.match(ln.rstrip("\n"))
        if not m or m["cls"] not in DROPCLS:
            continue
        flags[(m["job"], int(m["gi"]), int(m["turn"]), "m" + m["phase"])].append(m.groupdict())
    ev = []
    for l in open(sys.argv[2], errors="replace"):
        try:
            ev.append(json.loads(l))
        except ValueError:
            pass
    # The oracle applies a plan more than once (audit, rollback census, line check): keep one event per
    # (decision, line, outcome).
    a, seen = [], set()
    for e in ev:
        if e["ev"] != "A" or e.get("ctx") != "oracle":
            continue
        k = (e["job"], e["gi"], e["turn"], e["phase"], e["res"],
             tuple((x["card"], x["bill"], x.get("native", "")) for x in e["line"]))
        if k in seen:
            continue
        seen.add(k)
        a.append(e)
    tab = collections.Counter()
    ex = collections.defaultdict(list)
    unmatched = collections.Counter()
    for e in a:
        key = (e["job"], e["gi"], e["turn"], e["phase"])
        dropped = e["line"][-1]["card"]
        cands = [f for f in flags.get(key, []) if dropped in f["detail"]
                 and all(x["card"] in f["plan"] and XMatches(x, f["plan"]) for x in e["line"])]
        if not cands:
            unmatched[e["res"]] += 1
            continue
        classes = sorted(set(f["cls"] for f in cands))
        cls = classes[0] if len(classes) == 1 else "/".join(classes)
        tab[(e["res"], cls)] += 1
        if len(ex[(e["res"], cls)]) < 4:
            ex[(e["res"], cls)].append((e, cands[0]))
    ress = sorted(set(r for r, _ in tab))
    clss = sorted(set(c for _, c in tab))
    print("probe A events on oracle applies: %d; paired %d; unpaired by outcome %s" % (
        len(a), sum(tab.values()), dict(unmatched)))
    print("\n| probe outcome \\ oracle class | " + " | ".join(clss) + " |")
    print("|---|" + "---:|" * len(clss))
    for r in ress:
        print("| %s | " % r + " | ".join(str(tab.get((r, c), 0)) for c in clss) + " |")
    for k in sorted(ex):
        r, c = k
        if not (c in ("APPLY-DROP", "APPLY-DROP/PHANTOM") or (r == "realised")):
            continue
        print("\n## probe=%s oracle=%s" % k)
        for e, f in ex[k]:
            print("- %s gi=%d T%d %s plan={%s}\n  oracle: %s\n  probe line: %s" % (
                e["job"], e["gi"], e["turn"], e["phase"], f["plan"], f["detail"][:400],
                " > ".join("%s%s[%s%s]" % (x["card"], x["bill"], x.get("native", ""),
                                           ("->" + x["alt"]) if x.get("alt") else "") for x in e["line"])))


main()
