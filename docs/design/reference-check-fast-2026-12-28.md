# Reference safety check: primary checkout and one remote-object walk

The play viewer starts only from the primary checkout, so the routine session-close and landing check now scans that checkout. `scripts/check_references_safe.py --all` remains available for a deliberate audit, and an explicit worktree path remains required before removing or recreating that worktree. `safe_worktree_remove.sh` and `worktree_audit.py` already pass the path they remove.

The old scanner ran `git ls-tree -r` once per origin ref for each repository. This checkout had 1,216 origin refs; a 20-ref sample took 12.17 seconds, putting just the blob lookup near 12 minutes before worktree scanning. The new scanner sends all origin refs to one `git rev-list --objects --stdin -- references/` walk and builds the set of reachable reference blobs once. Historical blobs reachable through an origin branch count as protected. The local `references-autosave` tip remains checked separately, with its existing warning when a file is only local.

The primary-checkout check completed in 106.68 seconds and reported no unprotected references. `node test/viewer_reference_backup_check.js` passed the scanner cases: default primary scope, `--all` linked-worktree detection, explicit-path removal refusal, autosave protection, and a blob present only in origin branch history. The route test skipped because this documentation worktree has no Release engine binary. Python compilation, Node syntax and `git diff --check` also passed.

The scan is read-only and can start in the background during a session handover. If it reports an unprotected file, protect that file promptly. Script, documentation and test changes do not alter engine play or ground truth.
