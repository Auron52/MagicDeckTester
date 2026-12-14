#!/usr/bin/env python3
"""landing_scope.py -- how much smoke a push-queue lease validation needs (USER 2026-12-04).

A lease validates the tree it is about to push. Origin's tip was already validated in full by the
previous holder, and games are deterministic, so a smoke row can change only if one of ITS inputs
changed: the engine binary (src/, cmake/, build files), its deck's files, or the harness. When a
batch changes nothing but one or more decks' own files plus those decks' ground truth, every other
row's result is already known, and re-running it is the churn the lease exists to avoid.

    python3 scripts/landing_scope.py [--base origin/<shared>] [--head HEAD]

prints ONE line and exits 0:
    SCOPE deck <name>,<name>2hg,...   -> bash test/regression.sh --smoke --deck=<that list>
    SCOPE full <reason>               -> bash test/regression.sh --smoke
    SCOPE none <reason>               -> no smoke (no gated path, or only test/unit/*.cpp|.h changed)
(exit 2 only on a usage/git error). Scenarios always run in full: --deck does not filter them.

The rule is STRICT -- anything it cannot prove deck-local makes it FULL:
  * every changed GATED path (scripts/push_queue.py gated() + the tier closure) must be either
      - a file directly in a directory that some suite case reads its decklist or profile from
        (DECK_FILE / DECK_PROF in test/regression_cases.sh; the engine resolves every sibling
        artifact directory-relative off the profile), or
      - test/gt_logs/<key>.wins, test/regression_gt.txt key lines, or test/job_cost.tsv rows,
        each for a key whose case is in scope (regression_gt.txt '#' note lines are allowed);
  * every in-scope deck must have at least one smoke case;
  * the deck-local claim itself is checked by test/deck_scope_audit.py, which traces every
    file each smoke job touches. Re-run that audit after any change to how the engine or the
    harness finds files; a violation there means this scope is NOT safe.
"""
import argparse
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import push_queue as pq  # noqa: E402  (gated(), tier_closure(), git(), SHARED)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MODES = ("smoke", "regression", "overnight")
KEY_RE = re.compile(r"^(?P<case>[A-Za-z0-9]+)_(?P<mode>smoke|regression|overnight)_d\d+_s\d+$")


def load_cases(rev):
    """{case_name: {'dirs': {dir,...}, 'modes': {mode,...}}} from test/regression_cases.sh at `rev`."""
    text = pq.git("show", "%s:test/regression_cases.sh" % rev)
    script = text + r'''
for m in SMOKE REGRESSION OVERNIGHT; do
  arr="${m}_CASES[@]"
  for spec in "${!arr}"; do set -- $spec; printf 'CASE\t%s\t%s\n' "$m" "$1"; done
done
for k in "${!DECK_FILE[@]}"; do printf 'FILE\t%s\t%s\n' "$k" "${DECK_FILE[$k]}"; done
for k in "${!DECK_PROF[@]}"; do printf 'PROF\t%s\t%s\n' "$k" "${DECK_PROF[$k]}"; done
'''
    out = subprocess.run(["bash", "-s"], input=script, capture_output=True, text=True, cwd=ROOT, check=True).stdout
    files, profs, cases = {}, {}, {}
    for line in out.splitlines():
        kind, a, b = line.split("\t")
        if kind == "FILE":
            files[a] = b
        elif kind == "PROF":
            profs[a] = b
        else:
            cases.setdefault(b, set()).add(a.lower())
    res = {}
    for name, modes in cases.items():
        base = name[:-3] if name.endswith("2hg") else name   # regression.sh: <deck>2hg runs <deck>
        dirs = {os.path.dirname(p) for p in (files.get(base), profs.get(base)) if p}
        if not dirs:
            raise SystemExit("landing_scope: case %r has no DECK_FILE/DECK_PROF entry" % name)
        res[name] = {"dirs": dirs, "modes": modes}
    return res


def changed_lines(base, head, path):
    """(removed, added) content lines of `path` between base and head."""
    diff = pq.git("diff", "-U0", "--no-color", base, head, "--", path)
    rem, add = [], []
    for l in diff.splitlines():
        if l.startswith(("---", "+++")):
            continue
        if l.startswith("-"):
            rem.append(l[1:])
        elif l.startswith("+"):
            add.append(l[1:])
    return rem, add


def decide(base, head):
    cases = load_cases(head)
    base_cases = load_cases(base)
    if {n: sorted(c["dirs"]) for n, c in cases.items()} != {n: sorted(c["dirs"]) for n, c in base_cases.items()}:
        return "full", [], "the case -> deck directory map differs between base and head"
    closure = pq.tier_closure(head)
    paths = [p for p in pq.git("diff", "--name-only", "--no-renames", base, head).splitlines() if p]
    gated = [p for p in paths if pq.gated(p, closure)]
    if not gated:
        return "none", [], "no gated path changed"
    dir_cases = {}
    for n, c in cases.items():
        for d in c["dirs"]:
            dir_cases.setdefault(d, set()).add(n)

    scope, gt_files, unit_only = set(), [], []
    for p in gated:
        d = os.path.dirname(p)
        if p.startswith("test/unit/") and p.endswith((".cpp", ".h")):
            # Unit-test sources: smoke compiles no unit target and reads nothing under test/unit, so
            # no smoke row can move (USER 2026-12-14). They are covered by Windows CI and by the
            # overnight tier's mtg-test build. A CMakeLists.txt change (adding/removing a unit
            # source) is still a build file and still makes the scope FULL.
            unit_only.append(p)
            continue
        if p.startswith("decks/"):
            if d not in dir_cases:
                return "full", [], "%s: no suite case reads its directory, so its readers are unproven" % p
            scope |= dir_cases[d]
        elif p in ("test/regression_gt.txt", "test/job_cost.tsv") or (
                p.startswith("test/gt_logs/") and p.endswith(".wins") and d == "test/gt_logs"):
            gt_files.append(p)
        else:
            return "full", [], "%s is a shared input (engine, harness or tier script)" % p

    if not scope and not gt_files:
        return "none", [], "only unit-test sources changed (%d file(s)); smoke compiles none of them" % len(unit_only)

    # Ground-truth edits must belong to the decks in scope. A batch of GT alone (no deck file
    # changed) is a re-accept, and its scope is the decks whose keys moved.
    def key_case(key, where):
        m = KEY_RE.match(key)
        if not m or m.group("case") not in cases:
            raise ValueError("%s: unrecognised key %r" % (where, key))
        return m.group("case")

    gt_cases = set()
    try:
        for p in gt_files:
            if p.endswith(".wins"):
                gt_cases.add(key_case(os.path.basename(p)[:-5], p))
                continue
            rem, add = changed_lines(base, head, p)
            for l in rem + add:
                s = l.strip()
                if not s or (p.endswith("regression_gt.txt") and s.startswith("#")):
                    continue
                if p.endswith("job_cost.tsv"):
                    if s.startswith("#"):
                        raise ValueError("%s: header line changed" % p)
                    gt_cases.add(key_case(s.split("\t")[0], p))
                else:
                    if "=" not in s:
                        raise ValueError("%s: non-key line changed: %r" % (p, s[:80]))
                    gt_cases.add(key_case(s.split("=", 1)[0], p))
    except ValueError as e:
        return "full", [], str(e)

    if scope and not gt_cases <= scope:
        return "full", [], "ground truth changed for decks whose files did not: %s" % ",".join(sorted(gt_cases - scope))
    scope = scope or gt_cases
    # Close over shared directories: a <deck>2hg case reads the same files as <deck>.
    for n in list(scope):
        for d in cases[n]["dirs"]:
            scope |= dir_cases[d]
    no_smoke = sorted({d for n in scope for d in cases[n]["dirs"]}
                      - {d for n in scope if "smoke" in cases[n]["modes"] for d in cases[n]["dirs"]})
    if no_smoke:
        return "full", [], "no smoke case reads %s" % ",".join(no_smoke)
    smoke = sorted(n for n in scope if "smoke" in cases[n]["modes"])
    return "deck", smoke, "only these decks' files and ground truth changed"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--base", default="origin/" + pq.SHARED)
    ap.add_argument("--head", default="HEAD")
    a = ap.parse_args()
    try:
        kind, decks, why = decide(a.base, a.head)
    except (RuntimeError, subprocess.CalledProcessError) as e:
        print("landing_scope: %s" % e, file=sys.stderr)
        return 2
    if kind == "deck":
        print("SCOPE deck %s   # %s" % (",".join(decks), why))
    elif kind == "none":
        print("SCOPE none   # %s (no smoke needed)" % why)
    else:
        print("SCOPE full   # %s" % why)
    return 0


if __name__ == "__main__":
    sys.exit(main())
