# Overnight artifact fallback readiness — 2026-12-14

User authorized autonomous overnight continuation, with CMC Burn and/or Donate
mulligan generation if existing Coin/Triple/Orchard work runs out. Root owns this
decision; no fallback engine, scout, build or generation has launched.

Bounded read-only Codex audit completed with shared standby coverage. Both decks
pass `suite_gate.py --require` and have baseline profiles but no keep/raw/value/
journal siblings in the registered deck directories inspected. Each has ten user
references. Artifact absence alone is not correctness evidence.

| Deck | Documented prerequisite evidence | Same-run admission cost |
| --- | --- | --- |
| CMC Burn | `analysis-CMC Burn.md`, landing f55db197d: coverage/full verifier, 15-game Codex-play sweep with zero unresolved flags, accepted smoke/regression/overnight GT | 0.80× Hinata |
| Donate | `analysis-Donate.md`, ad0e318b2 and final isolation 1261c7c08: full verifier and repaired invariant-driver rerun, 15-game Codex-play sweep with zero unresolved flags, all three accepted GT tiers | 2.33× Hinata, supersedes earlier 1.57× |

The `ready-*-static.json` files under build/scratch/claude-triple-fold/rb skip
runtime checks and do not prove fresh runtime correctness. Donate's historical
unlimited tie-break recovery diagnostic remains explicitly inconclusive; the
larger paired PLAY check favored the existing default. Do not invent a confirmed
new defect or a completed recovery from that diagnostic.

Before launch, choose one committed, clean source in a dedicated persistent
generation checkout, preserving PRIMARY and every other owner's files. Confirm
that the existing correctness evidence covers intervening play changes. Inspected
PRIMARY PGO stamp 4e50069c differed from source 5eb6e0a4: rebuild fresh PGO through
the standard workflow, never silently use that stale binary. No viewer runs in
the generation checkout.

Baseline profile stage is complete. Do not regenerate it merely to repeat the
workflow. Neither deck's baseline profile records mull_gen_depth/budget or expected
K; those settings and the overnight projection remain unmeasured. Prefer CMC Burn
first based on the documented admission cost, then Donate.

```sh
python3 scripts/suite_gate.py --require 'decks/CMC Burn'
bash scripts/mullgen.sh run 'decks/CMC Burn' fast
# After the actual mulligan adoption gates, a later serial artifact stage:
bash scripts/valueleaf.sh run 'decks/CMC Burn'
```

Substitute `decks/Donate` for Donate. The driver screens generation settings and
performs validation; preserve its journals and exact frozen provenance. A separate
recommend scout, settings screen and generation must each own the box: no H/S
engine, viewer build or other artifact stage alongside them. Native deck paths
must remain intact so profile discovery and suite validation resolve correctly.
Do not bypass the 3× Hinata admission gate or infer overnight fit from it.

Read authoritative `.claude/skills/mulligan-profile.md` and analyze-deck Stage 4
before launch. Order remains profile → mulligan adoption → value leaf. No new
permission gate is introduced; use the user's existing scope and stated priority.

Audit close checks: GT consistency 1,762 / zero stale / zero missing; reference
safety 209 trees PASS. No repository source/deck/reference/GT files changed and
no engines or generation launched by the audit agent. Its scoped goal completed;
root's broader repository goal remains ACTIVE.
