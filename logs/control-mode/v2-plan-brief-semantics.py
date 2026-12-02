# Scratch: arm (a) plan cost if "-lock_piece" / "-land_destruction" dropped a merged Opalescence effect WHOLE (the
# brief's example semantics), "-blocker" only the bodies. Not a driver option: a cost figure for the USER question.
import sys
sys.path.insert(0, "/workspaces/MagicDeckTester/.claude/worktrees/control-mode/scripts")
import control_replay as cr
_orig = cr.drop_kind
def brief_drop(effs, kind):
    out = [e for e in effs if not ("parts" in e and kind in ("lock_piece", "land_destruction")
                                   and kind in cr.effect_kinds(e))]
    return _orig(out, kind)
cr.drop_kind = brief_drop
sys.exit(cr.main(sys.argv[1:]))
