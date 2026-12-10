#!/usr/bin/env python3
"""Prototype A's ORDERING-CASE census (mana-redesign spike, report section 9.4).

Reads the stderr of a run made with MTG_RESOURCE_ORDER_SEARCH=1 (the diagnostic order search):
  [resource-ordering-case] ... plan=<steps>| pays-in=<steps>|   one line per line only ANOTHER order pays
  [resource-order-stats] ... n= plan= rule= other= none= sig=<enablers>|   per game and enabler signature

and groups the ordering cases by signature (the line's enablers, sorted, each "card@host(T/U)" for an Aura) and by
the paying order of those enablers. Per signature it prints how many solved lines hold it (n), how they were answered
(the plan's order, an engine-rule reorder, only another order, none) and the FALLBACK-FIRING RATE = other / n: how
often the ideal order (today's plan order + rule reorders) fails while the condition (these enablers in the line)
holds and another order pays. One repro per group (job, gi, seed, turn, site).

usage: mana_order_cases.py <err files...> [--top N]
"""
import argparse
import collections
import re

CASE = re.compile(r"\[resource-ordering-case\] T(?P<t>\d+) site=(?P<site>\S+) seed=(?P<seed>\d+) gi=(?P<gi>-?\d+) "
                  r"job=(?P<job>\S+) (?:proof=(?P<proof>\S+) sig=(?P<sig>.*?) )?"
                  r"(?:ideal-ids=(?P<ideal_ids>\S*) paid-ids=(?P<paid_ids>\S*) )?"
                  r"(?:input=(?P<input>.*?) )?plan=(?P<plan>.*?) pays-in=(?P<pays>.*)$")
STATS = re.compile(r"\[resource-order-stats\] job=(?P<job>\S+) gi=(?P<gi>-?\d+) n=(?P<n>\d+) plan=(?P<plan>\d+) "
                   r"rule=(?P<rule>\d+) other=(?P<other>\d+) none=(?P<none>\d+) sig=(?P<sig>.*)$")


def steps(s):
    return [x for x in s.split("|") if x]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("files", nargs="+")
    ap.add_argument("--top", type=int, default=30)
    args = ap.parse_args()
    census = collections.defaultdict(lambda: [0, 0, 0, 0, 0])   # sig -> n, plan, rule, other, none
    proofs, verified, identities = collections.Counter(), collections.Counter(), collections.Counter()
    groups = collections.defaultdict(lambda: {"n": 0, "orders": collections.Counter(), "repro": None, "decks": collections.Counter()})
    for f in args.files:
        for ln in open(f, errors="replace"):
            ln = ln.rstrip("\n")
            m = STATS.search(ln)
            if m:
                c = census[m.group("sig")]
                for i, k in enumerate(("n", "plan", "rule", "other", "none")):
                    c[i] += int(m.group(k))
                continue
            m = CASE.search(ln)
            if not m:
                continue
            proof = m.group("proof")
            proofs[proof or "legacy-unverified"] += 1
            if proof is not None and proof != "pass":
                continue
            if proof == "pass":
                verified[m.group("sig")] += 1
            plan, pays = steps(m.group("plan")), steps(m.group("pays"))
            ideal_ids, paid_ids = m.group("ideal_ids"), m.group("paid_ids")
            if ideal_ids is not None:
                before = [x for x in ideal_ids.split(",") if x]
                after = [x for x in paid_ids.split(",") if x]
                identities["same-step-order" if before == after else "changed-step-order"] += 1
                if plan == pays and before != after:
                    identities["changed-identities-with-same-labels"] += 1
            # the group: the line's enablers are what the order search permutes; the census signature is the sorted
            # multiset of every step that names an Aura host or a land, plus untappers / rituals by card name -- here
            # approximated by the steps whose position differs between the plan and the paying order.
            moved = [p for i, p in enumerate(pays) if i >= len(plan) or plan[i] != p]
            if ideal_ids is not None and len(before) == len(plan) and len(after) == len(pays):
                moved = [p for i, p in enumerate(pays) if i >= len(before) or before[i] != after[i]]
            key = "|".join(sorted(moved)) + "|"
            g = groups[key]
            g["n"] += 1
            g["orders"][" > ".join(x for x in pays if x in moved)] += 1
            g["decks"][m.group("job")] += 1
            if g["repro"] is None:
                g["repro"] = "job=%s gi=%s seed=%s T%s site=%s plan=%s pays-in=%s" % (
                    m.group("job"), m.group("gi"), m.group("seed"), m.group("t"), m.group("site"), "|".join(plan), "|".join(pays))
                if m.group("input") is not None:
                    g["repro"] += " input=" + m.group("input")
                if proof is not None:
                    g["repro"] += " proof=" + proof
                if ideal_ids is not None:
                    g["repro"] += " ideal-ids=" + ideal_ids + " paid-ids=" + paid_ids
    has_proof = any(k != "legacy-unverified" for k in proofs)
    print("Replay proof outcomes: %s. Failed embedded proofs are excluded from the case groups.\n" % dict(proofs))
    if identities:
        print("Verified witness step identities: %s.\n" % dict(identities))
    if proofs["legacy-unverified"]:
        print("Legacy cases have no embedded replay proof; their model-only counts do not establish recovery.\n")
    print("## Ordering cases grouped by the steps the paying order moves (%d cases, %d groups)\n" % (
        sum(g["n"] for g in groups.values()), len(groups)))
    for key, g in sorted(groups.items(), key=lambda kv: -kv[1]["n"])[:args.top]:
        print("* %d  [%s]  decks: %s" % (g["n"], key, dict(g["decks"])))
        for o, n in g["orders"].most_common(3):
            print("    order %d: %s" % (n, o))
        print("    repro: %s" % g["repro"])
    print("\n## Census by enabler signature (solved lines holding it; top by 'other')\n")
    if has_proof:
        print("| signature | n | ideal | rule | other flow | verified fallback | none | verified / n |")
        print("|---|---|---|---|---|---|---|---|")
    else:
        print("| signature | n | plan order | rule reorder | only another order | none | model-only fallback rate |")
        print("|---|---|---|---|---|---|---|")
    rows = sorted(census.items(), key=lambda kv: (-verified[kv[0]], -kv[1][3]) if has_proof else (-kv[1][3],))
    for sig, c in rows[:args.top]:
        if c[3] == 0:
            break
        if has_proof:
            rate = "mixed legacy" if proofs["legacy-unverified"] else "%.2f%%" % (100.0 * verified[sig] / max(1, c[0]))
            print("| %s | %d | %d | %d | %d | %d | %d | %s |" % (sig, c[0], c[1], c[2], c[3], verified[sig], c[4], rate))
        else:
            print("| %s | %d | %d | %d | %d | %d | %.2f%% |" % (sig, c[0], c[1], c[2], c[3], c[4], 100.0 * c[3] / max(1, c[0])))
    tot = [sum(c[i] for c in census.values()) for i in range(5)]
    print("\nAll signatures: n=%d plan=%d rule=%d other=%d none=%d (other / n = %.3f%%)" % (
        tot[0], tot[1], tot[2], tot[3], tot[4], 100.0 * tot[3] / max(1, tot[0])))
    if has_proof:
        print("Verified fallback witnesses in census signatures: %d (uncached queries, not unique game improvements)." %
              sum(verified[sig] for sig in census))


if __name__ == "__main__":
    main()
