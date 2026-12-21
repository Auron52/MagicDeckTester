#!/usr/bin/env python3
"""Count search/executor "twin" comment BLOCKS in src/ and bucket them by functional area.

A block = a run of consecutive comment lines (// ...). It counts as a TWIN block when it contains a
twin word (twin, lockstep, mirror, "in step", "same as the executor/rollout") AND names a side of the
search/executor pair (executor, rollout, apply_one, ApplyPlanDirect, TakeTurn, CastSpellFromHand,
search side, real game). Each block is assigned to the FIRST area whose keywords hit (ordered list).
Usage: python3 count_twins.py <repo-root> [--by-file] [--examples N]
"""
import os, re, sys, collections

ROOT = sys.argv[1] if len(sys.argv) > 1 else "."
BY_FILE = "--by-file" in sys.argv
EX = int(sys.argv[sys.argv.index("--examples") + 1]) if "--examples" in sys.argv else 0

TWIN = re.compile(r"\btwins?\b|lockstep|\bin step\b|\bmirror(s|ed|ing)?\b|same as the (executor|rollout)", re.I)
SIDE = re.compile(r"executor|rollout|apply_one|ApplyPlanDirect|TakeTurn|CastSpellFromHand|search side|"
                  r"real game|real path|both worlds|both sides|either side", re.I)

# Ordered: first hit wins. Keywords are matched against the whole block, lower-cased.
AREAS = [
    ("breakpoint/continuation", r"breakpoint|\bbp_|continuation|re-?solve|resume|bp site|site ?9|segment|committed line|records?\b.*replay|replay"),
    ("mana payment",            r"tapforcost|\bpay(s|ing|ment|er)?\b|mana|float|tap order|untapped|ritual|treasure|reserv"),
    ("land play",               r"\bland drop|play(ed)? (a |the )?land|karoo|fetch|land_slot|landfall|bounce land|crossing"),
    ("combat",                  r"combat|attack|block|firebreath|declare"),
    ("activated abilities",     r"activat|\bsac(rifice)? outlet|outlet|ability|vial|equip|pod\b|untap"),
    ("triggers",                r"trigger|\betb\b|enters|on-cast|cast trigger|watcher|death|dies"),
    ("draw/dig/reveal",         r"\bdraw|\bdig|reveal|scry|library|shuffle|tutor|cantrip|surveil|miracle|madness|discard"),
    ("tokens/counters",         r"token|counter"),
    ("casting (modes/targets/cost)", r"\bcast|kick|bestow|adventure|evoke|convoke|target|\bx\b|cost|alt"),
    ("cleanup/end of phase/SBA",r"cleanup|end of (turn|phase)|staged|hand size|state-based|\bsba\b|legend"),
]
AREAS = [(n, re.compile(p, re.I)) for n, p in AREAS]

def blocks(path):
    cur, start = [], 0
    with open(path, errors="replace") as f:
        for i, line in enumerate(f, 1):
            s = line.strip()
            m = re.search(r"//(.*)$", line)
            if s.startswith("//") or (m and not cur and False):
                if not cur: start = i
                cur.append(s[2:])
            else:
                # trailing // comment on a code line counts as its own one-line block
                if cur: yield start, " ".join(cur); cur = []
                if m and "//" in line and not s.startswith("//"):
                    yield i, m.group(1)
    if cur: yield start, " ".join(cur)

multi = collections.Counter(); tot = collections.Counter(); per_file = collections.Counter(); ex = collections.defaultdict(list)
twin_word_lines = 0
for dp, _, fs in os.walk(os.path.join(ROOT, "src")):
    for fn in fs:
        if not fn.endswith((".cpp", ".h")): continue
        p = os.path.join(dp, fn); rel = os.path.relpath(p, ROOT)
        for ln, text in blocks(p):
            if not (TWIN.search(text) and SIDE.search(text)): continue
            area = next((n for n, rx in AREAS if rx.search(text)), "other")
            tot[area] += 1; per_file[rel] += 1
            for n, rx in AREAS:
                if rx.search(text): multi[n] += 1
            if len(ex[area]) < EX: ex[area].append(f"{rel}:{ln}")
print(f"twin blocks total: {sum(tot.values())}")
for a, c in tot.most_common(): print(f"  {c:5d}  {a}" + (("   e.g. " + ", ".join(ex[a])) if EX else ""))
print("multi-label (a block counts in every area it mentions):")
for a, c in multi.most_common(): print(f"  {c:5d}  {a}")
if BY_FILE:
    print("by file:")
    for f, c in per_file.most_common(15): print(f"  {c:5d}  {f}")
