#!/usr/bin/env python3
"""Turn the probe's [linepay] exit lines (stderr) into the step-0 report's per-deck tables."""
import re, sys
def parse(path):
    rows = {}
    for ln in open(path, errors="replace"):
        if not ln.startswith("[linepay] job="):
            continue
        kv = {}
        sect = ""
        for tok in ln.strip().split()[1:]:
            if tok in ("A", "B"):
                sect = tok + "_"
                continue
            if "=" in tok:
                k, v = tok.split("=", 1)
                key = k if k == "job" or not sect else sect + k
                kv[key] = v
        rows[kv["job"]] = kv
    return rows
def i(r, k):
    try:
        return int(r.get(k, "0"))
    except ValueError:
        return 0
def main():
    allrows = parse(sys.argv[1])
    # Jobs are keyed <deck>@<ctx> (ctx: real / trial / search). argv[2] (optional): a ctx to keep, or "sum" (default)
    # to add the contexts per deck; argv[2]="ctx" prints one row per context summed over decks.
    mode = sys.argv[2] if len(sys.argv) > 2 else "sum"
    rows = {}
    for job, r in allrows.items():
        deck, _, ctx = job.partition("@")
        key = ctx if mode == "ctx" else deck
        if mode not in ("sum", "ctx") and ctx != mode:
            continue
        acc = rows.setdefault(key, {"job": key})
        for k, v in r.items():
            if k == "job":
                continue
            if k.endswith("max_us"):
                acc[k] = str(max(i(acc, k), int(v)))
            elif "hist" in k:
                old = [int(x) for x in acc.get(k, "0/0/0/0/0/0/0/0").split("/")]
                acc[k] = "/".join(str(a + int(b)) for a, b in zip(old, v.split("/")))
            else:
                try:
                    acc[k] = str(i(acc, k) + int(v))
                except ValueError:
                    acc[k] = v
    tot = {}
    print("### Hook A (applier mana drops)\n")
    print("| deck | applies | casts | drops | per 1k applies | single | unmodeled | root-infeasible | realised | exhausted | capped | err | payer calls | ms | max ms |")
    print("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    keysA = ["applies", "casts", "A_drops", "A_single", "A_unmod", "A_root_inf", "A_realised", "A_exhausted", "A_capped", "A_err", "A_nodes", "A_us"]
    for job in sorted(rows):
        r = rows[job]
        for k in keysA + ["B_lrk_all", "B_lrk_cast", "B_frames", "B_last", "B_unmod", "B_greedy_ok", "B_greedy_strands", "B_realised", "B_exhausted", "B_capped", "B_err", "B_nodes", "B_us"]:
            tot[k] = tot.get(k, 0) + i(r, k)
        tot["A_max_us"] = max(tot.get("A_max_us", 0), i(r, "A_max_us"))
        tot["B_max_us"] = max(tot.get("B_max_us", 0), i(r, "B_max_us"))
    def rowA(name, r, mx):
        ap = max(1, i(r, "applies"))
        print("| %s | %d | %d | %d | %.2f | %d | %d | %d | %d | %d | %d | %d | %d | %.0f | %.1f |" % (
            name, i(r, "applies"), i(r, "casts"), i(r, "A_drops"), 1000.0 * i(r, "A_drops") / ap, i(r, "A_single"),
            i(r, "A_unmod"), i(r, "A_root_inf"), i(r, "A_realised"), i(r, "A_exhausted"), i(r, "A_capped"), i(r, "A_err"),
            i(r, "A_nodes"), i(r, "A_us") / 1000.0, mx / 1000.0))
    for job in sorted(rows):
        rowA(job, rows[job], i(rows[job], "A_max_us"))
    rowA("**all**", tot, tot["A_max_us"])
    print("\n### Hook B (line-keep firings)\n")
    print("| deck | lrk fires (all) | in recorded casts | frames | last cast | unmodeled | greedy ok | greedy strands | bt realised | bt exhausted | capped | err | payer calls | ms | max ms |")
    print("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    def rowB(name, r, mx):
        print("| %s | %d | %d | %d | %d | %d | %d | %d | %d | %d | %d | %d | %d | %.0f | %.1f |" % (
            name, i(r, "B_lrk_all"), i(r, "B_lrk_cast"), i(r, "B_frames"), i(r, "B_last"), i(r, "B_unmod"),
            i(r, "B_greedy_ok"), i(r, "B_greedy_strands"), i(r, "B_realised"), i(r, "B_exhausted"), i(r, "B_capped"),
            i(r, "B_err"), i(r, "B_nodes"), i(r, "B_us") / 1000.0, mx / 1000.0))
    for job in sorted(rows):
        rowB(job, rows[job], i(rows[job], "B_max_us"))
    rowB("**all**", tot, tot["B_max_us"])
    print("\n### Node histograms (payer calls: 0 / 1 / 2-4 / 5-16 / 17-64 / 65-256 / 257-1024 / >1024)\n")
    for job in sorted(rows):
        r = rows[job]
        print("- %s: A realised %s; A not realised %s; B %s" % (job, r.get("A_hist_real"), r.get("A_hist_fail"), r.get("B_hist")))
main()
