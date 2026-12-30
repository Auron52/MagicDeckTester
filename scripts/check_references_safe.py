#!/usr/bin/env python3
"""Is every hand-played reference game SAFE? Check the primary checkout at session close;
check a named worktree before removing, pruning, or recreating it.

WHY. The play viewer saves the user's hand-played games under <checkout>/references/. On 2026-10-05
a week of them was lost because a viewer had been started from a scratch worktree that was then
wiped with the container. A reference is SAFE only when its exact bytes are on a branch that lives
on origin (or on the play viewer's references-autosave branch). Anything else is one
`git worktree remove`, `git clean`, or container rebuild away from being gone forever.

WHAT. For the primary checkout, every linked worktree with --all, or just the PATHs given,
list each file under references/ that is untracked or modified vs HEAD and whose blob is NOT
reachable from any of:
  * refs/remotes/origin/*        (all of origin's branches, as last fetched)
  * refs/heads/references-autosave and refs/remotes/origin/references-autosave
Exit 1 if any such file exists (each is printed with the command that would protect it), else 0.

  python3 scripts/check_references_safe.py              # primary checkout only
  python3 scripts/check_references_safe.py --all        # deliberate audit of every worktree
  python3 scripts/check_references_safe.py <path> ...   # only these checkouts/worktrees
  python3 scripts/check_references_safe.py --fetch      # `git fetch origin` first (fresher refs)

The scan is read-only. Start it in the background during a session handover; do not hold the
handover just to wait for it. If it finds an unprotected file, commit and push that file.

A file that is ONLY on the local references-autosave branch counts as present but is reported as a
WARNING (the branch is in the shared object store, so it survives a worktree removal -- not a
container rebuild). Push it: `git push origin references-autosave`.
"""
import os
import subprocess
import sys

AUTOSAVE = "references-autosave"


def git(cwd, *args, check=True):
    r = subprocess.run(["git", *args], cwd=cwd, capture_output=True)
    if check and r.returncode != 0:
        raise RuntimeError(f"git {' '.join(args)} (in {cwd}) failed: {r.stderr.decode(errors='replace').strip()}")
    return r


def worktrees(any_checkout):
    out = git(any_checkout, "worktree", "list", "--porcelain").stdout.decode()
    trees = []
    for block in out.split("\n\n"):
        wt = {}
        for line in block.splitlines():
            k, _, v = line.partition(" ")
            wt[k] = v or True
        if "worktree" in wt and "bare" not in wt:
            trees.append(wt["worktree"])
    return trees


def blobs_in(repo, ref):
    """Set of blob ids under references/ at `ref` (empty if the ref does not exist)."""
    if git(repo, "rev-parse", "--verify", "-q", ref, check=False).returncode != 0:
        return set()
    out = git(repo, "ls-tree", "-r", "-z", ref, "--", "references").stdout.decode(errors="replace")
    s = set()
    for ent in out.split("\0"):
        if ent:
            s.add(ent.split("\t", 1)[0].split()[2])
    return s


def remote_reference_blobs(repo):
    """Blob ids reachable through references/ from origin's branches, in one Git walk.

    A blob in a branch's history remains protected by that branch even if it is no longer
    in the tip tree. Tree ids in rev-list's output cannot equal a hash-object blob id.
    """
    refs = git(repo, "for-each-ref", "--format=%(refname)", "refs/remotes/origin").stdout.splitlines()
    refs = [ref for ref in refs if not ref.endswith(b"/HEAD")]
    if not refs:
        return set()
    r = subprocess.run(["git", "rev-list", "--objects", "--stdin", "--", "references/"],
                       cwd=repo, input=b"\n".join(refs) + b"\n", capture_output=True)
    if r.returncode != 0:
        raise RuntimeError(f"git rev-list --objects (in {repo}) failed: "
                           f"{r.stderr.decode(errors='replace').strip()}")
    return {line.split(b" ", 1)[0].decode("ascii") for line in r.stdout.splitlines()
            if b" references/" in line}


def head_protected_by_upstream(repo):
    """A pushed ancestor needs no per-blob history scan for its tracked files."""
    upstream = git(repo, "rev-parse", "--symbolic-full-name", "@{upstream}", check=False)
    ref = upstream.stdout.decode().strip()
    return (upstream.returncode == 0 and ref.startswith("refs/remotes/origin/")
            and git(repo, "merge-base", "--is-ancestor", "HEAD", ref, check=False).returncode == 0)


def at_risk_files(tree):
    """Untracked or modified (not deleted) files under references/ in worktree `tree`."""
    out = git(tree, "status", "--porcelain=v1", "-z", "--untracked-files=all", "--", "references").stdout
    ents = out.decode(errors="replace").split("\0")
    files, i = [], 0
    while i < len(ents):
        e = ents[i]
        i += 1
        if not e:
            continue
        xy, p = e[:2], e[3:]
        if xy[0] in "RC":
            i += 1
        if "D" in xy:
            continue
        if os.path.isfile(os.path.join(tree, p)):
            files.append(p)
    return files


def main(argv):
    do_fetch = "--fetch" in argv
    scan_all = "--all" in argv
    unknown = [a for a in argv if a.startswith("--") and a not in ("--fetch", "--all")]
    if unknown:
        raise RuntimeError(f"unknown option(s): {' '.join(unknown)}")
    paths = [a for a in argv if not a.startswith("--")]
    if scan_all and paths:
        raise RuntimeError("--all cannot be combined with worktree paths")
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    anchor = paths[0] if paths else here
    if do_fetch:
        r = git(anchor, "fetch", "--quiet", "origin", check=False)
        if r.returncode != 0:
            print("WARNING: git fetch origin failed; using the remote refs as last fetched:",
                  r.stderr.decode(errors="replace").strip())

    if paths:
        trees = [os.path.abspath(p) for p in paths]
    else:
        trees = worktrees(anchor)
        if not scan_all:
            trees = trees[:1]
    unsafe, warn, scanned = [], [], 0
    remote_cache = {}
    for tree in trees:
        if not os.path.isdir(tree):
            print(f"skip: {tree} (worktree directory is missing -- prunable)")
            continue
        top = git(tree, "rev-parse", "--show-toplevel").stdout.decode().strip()
        common = os.path.realpath(git(tree, "rev-parse", "--path-format=absolute",
                                      "--git-common-dir").stdout.decode().strip())
        files = at_risk_files(top)
        out = git(top, "ls-tree", "-r", "-z", "HEAD", "--", "references", check=False).stdout.decode(errors="replace")
        scanned += 1
        # The primary checkout normally trails its pushed upstream. Every tracked reference
        # in that HEAD is already protected, so avoid walking all origin history when nothing
        # under references/ has changed locally. An unpushed HEAD or any changed file still
        # takes the full blob check below.
        if not files and (not out or head_protected_by_upstream(top)):
            continue
        if common not in remote_cache:
            remote_cache[common] = (remote_reference_blobs(top),
                                    blobs_in(top, "refs/heads/" + AUTOSAVE))
        remote, local_autosave = remote_cache[common]
        # COMMITTED but never pushed: safe from `git worktree remove` while a BRANCH holds it (the
        # branch lives in the shared repo), lost to gc if HEAD is detached.
        branch = git(top, "symbolic-ref", "-q", "--short", "HEAD", check=False).stdout.decode().strip()
        for ent in out.split("\0"):
            if not ent:
                continue
            meta, p = ent.split("\t", 1)
            if p in files:
                continue
            blob = meta.split()[2]
            if blob in remote or blob in local_autosave:
                continue
            if branch:
                warn.append(f"{os.path.join(top, p)}  [committed on local branch '{branch}', NOT on origin -- push it]")
            else:
                unsafe.append((top, p + "  [committed on a DETACHED HEAD only]"))
        for f in files:
            blob = git(top, "hash-object", "--", os.path.join(top, f)).stdout.decode().strip()
            full = os.path.join(top, f)
            if blob in remote:
                continue
            if blob in local_autosave:
                warn.append(full)
            else:
                unsafe.append((top, f))

    print(f"scanned {scanned} checkout(s)/worktree(s) for unprotected reference games")
    for full in warn:
        print(f"  WARN (only on LOCAL {AUTOSAVE}; run `git push origin {AUTOSAVE}`): {full}")
    if unsafe:
        print(f"UNSAFE: {len(unsafe)} reference file(s) exist ONLY in a working tree:")
        for top, f in unsafe:
            print(f"  {os.path.join(top, f)}")
        print("Protect them BEFORE removing anything -- commit (commit-only rule) and push, e.g.:")
        for top in sorted({t for t, _ in unsafe}):
            fs = " ".join(f"'{f.split('  [')[0]}'" for t, f in unsafe if t == top)
            print(f"  git -C '{top}' add -- {fs} && git -C '{top}' commit -m 'refs: protect user references' && git -C '{top}' push")
        return 1
    print("OK: every untracked/modified reference is on origin or on the autosave branch.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except RuntimeError as e:
        print("ERROR:", e, file=sys.stderr)
        sys.exit(2)
