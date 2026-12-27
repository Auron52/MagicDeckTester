#!/usr/bin/env python3
"""Render the generated appendices of docs/design/control-mode-shared-engine-changes.md.

Inputs (logs/control-decks/): int9_commits.txt (collect.sh), all.tsv (classification), churn.tsv.
Usage: render.py <head.md> <out.md>
"""
import re
import sys
from collections import OrderedDict, defaultdict

D = "/workspaces/MagicDeckTester/.claude/worktrees/shared-engine-list/logs/control-decks"
head_path, out_path = sys.argv[1], sys.argv[2]

commits = OrderedDict()
cur = None
for line in open(f"{D}/int9_commits.txt"):
    m = re.match(r"^== (\w+) (\S+) (.*)$", line)
    if m:
        cur = m.group(1)
        commits[cur] = {"date": m.group(2), "subj": m.group(3), "files": [], "tests": ""}
        continue
    m = re.match(r"^\s+F: (.*?)\| duelfiles=(\d+) \| T: (.*)$", line)
    if m and cur:
        commits[cur]["files"] = m.group(1).split()
        commits[cur]["duel"] = int(m.group(2))
        commits[cur]["tests"] = m.group(3).strip()

cls = {}
for line in open(f"{D}/all.tsv"):
    line = line.rstrip("\n")
    if not line or line.startswith("#"):
        continue
    h, tag, eff, note = line.split("\t")
    cls[h[:9]] = (tag, eff, note)

churn = {}
for line in open(f"{D}/churn.tsv"):
    f, c, p = line.rstrip("\n").split("\t")
    churn[f] = (int(c), int(p))

HOT = {"src/ai/TurnSolver.cpp", "src/ai/DecisionProviders.cpp", "src/ai/AIEngine.cpp",
       "src/ai/ManaPayment.cpp", "src/core/SpellEffects.h"}


def risk(path):
    c, p = churn.get(path, (0, 0))
    if p == 0:
        return "none (file untouched on phase-1-2)" if c else "none"
    if path in HOT or p >= 2000:
        return f"HIGH ({p} lines churned on phase-1-2)"
    if p >= 300:
        return f"medium ({p} lines on phase-1-2)"
    return f"low ({p} lines on phase-1-2)"


MARK = {"moves-GT": "*", "unknown": "?", "identical": "", "n/a": ""}
TAG_ORDER = ["RULES-FIX", "ENGINE-FIX", "HOOK-OFF", "GOLDFISH-PLAY", "CARD-DATA",
             "DUEL-ONLY-IN-SHARED", "TEST", "TOOLING"]

per_file = defaultdict(list)
for h, c in commits.items():
    for f in c["files"]:
        per_file["src/" + f if not f.startswith(("tools/", "CMakeLists", "cmake", "build.sh")) else f].append(h)


def area(p):
    for a in ("src/core/", "src/ai/", "src/cards/", "src/runner/", "src/analyzer/", "src/main", "tools/", "CMake", "cmake", "build"):
        if p.startswith(a):
            return a
    return "zz"


out = [open(head_path).read().rstrip("\n"), ""]
out.append("## Appendix A: per-file index (every commit touching each shared file)")
out.append("")
out.append("Each line lists the commits of one tag that touch the file, in branch order (a commit with two tags appears "
           "under both). Suffix `*` = goldfish GT moves, `?` = goldfish effect unknown; no suffix = identical or n/a. "
           "Churn = lines added+deleted since the merge base on each branch (`git diff --numstat`). Full notes per commit "
           "are in Appendix B.")
out.append("")
order = sorted(per_file, key=lambda p: (area(p), -churn.get(p, (0, 0))[0], p))
for p in order:
    hs = per_file[p]
    c, pp = churn.get(p, (0, 0))
    out.append(f"### `{p}`")
    out.append(f"control-mode churn {c} / phase-1-2 churn {pp}; conflict risk: {risk(p)}; {len(hs)} commits")
    out.append("")
    groups = defaultdict(list)
    for h in hs:
        tag, eff, _ = cls.get(h, ("UNCLASSIFIED", "unknown", ""))
        for t in tag.split("+"):
            groups[t].append(h + MARK.get(eff, ""))
    for t in TAG_ORDER + sorted(set(groups) - set(TAG_ORDER)):
        if t in groups:
            out.append(f"- **{t}** ({len(groups[t])}): " + ", ".join(f"`{x}`" for x in groups[t]))
    out.append("")

out.append("## Appendix B: every classified commit (branch order, `git log --reverse 1c5ab04be..origin/wip/ctl-int9`)")
out.append("")
out.append("| # | commit | date | tag | goldfish | note |")
out.append("|---|---|---|---|---|---|")
for i, (h, c) in enumerate(commits.items(), 1):
    tag, eff, note = cls.get(h, ("UNCLASSIFIED", "unknown", ""))
    note = note.replace("|", "/")
    out.append(f"| {i} | `{h}` | {c['date']} | {tag} | {eff} | {note} |")
out.append("")
open(out_path, "w").write("\n".join(out))
print(len(commits), "commits;", len(per_file), "files")
