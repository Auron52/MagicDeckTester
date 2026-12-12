# Triple Triad: remaining declared-attack priority boundary

This is the next bounded implementation target after the owned cleanup packet. It is not an implementation or admission certificate. Last combined verification is V50 (source d59edee52); V51 cleanup source0ab777279 is frozen and running. Do not modify its sources or inputs.

## Direct shipped-list defect

The shipped list has three Emrakul, the Aeons Torn, one Kozilek, Butcher of Truth and one Ulamog, the Ceaseless Hunger. Native combat already captures each physical declared attacker, its selected defending head and its attack-effect counts. Actual GameEngine::CombatPhase and forecast SimulateOneCombatAfterTitan still call ApplyAnnihilatorToDeclaredHeads / ApplyDeclaredAttackExileDefenderTop synchronously. Neither effect has an owned stack trigger, and the shared response host excludes combat. A player therefore cannot respond before these attack triggers resolve.

The existing defending-head chooser and its exact combat-position/depth/budget/staged-card suffix are validated by V50. Preserve that chooser; this target concerns trigger scheduling and response timing.

## Required boundary

CR508.1f taps nonvigilance attackers before priority; CR508.1m/508.2b puts their attack triggers on the stack; CR508.2 then gives priority. CR702.86 defines annihilator as a triggered ability. Primary source: [Wizards comprehensive rules, effective November 6, 2026](https://media.wizards.com/2026/downloads/MagicCompRules%2020261106.txt).

- Capture owned source Card, controller, defending head and effect count once at declaration. Source departure does not remove its pending trigger. Preserve physical origin/head routing.
- Tap nonvigilance declared attackers before any response menu. Current declarations only select; ordinary damage taps them later. The existing TapDeclaredAttackersBeforePump contains a legacy environment gate, so calling that wrapper alone is not an unconditional rules guarantee.
- Queue one real entry per captured ability. Resolve only one entry for a pass; a response can precede the first trigger or occur between pending triggers. Trigger-order choices must be explicit, or use a reviewed provider restriction; do not hide a generic first-order choice.
- Limit the new response window to the actual declare-attackers trigger segment. Do not open all combat steps by testing phase alone. Reconstruct surviving combat participants from physical IDs after responses; retain declared counts and any token/end-of-combat receipts without redeclaring.
- Use the same current-node completed response search in actual and forecast hosts. Score from the current declaration through its exact remaining combat position, not an earlier main or a repeated declaration. Keep current depth, max turns, shared budget, M2 setting, TT and held staged receipt authoritative.
- Complete-only comparison and real payload rebinding must retain a current legal baseline under the agreed shallow budget contract. A partial prefix, pending stack or hard-cut null is not a scored completed combat. Whole-game trials at positive depth must use the same node.
- Preserve one NoteAttacksDeclared event, one set of attack records, and one staged-card restoration. Do not queue triggers twice while resuming the suffix. Preserve ordinary step mana boundaries and test actual versus forecast state.
- Human and unpruned menus retain the full legal response and ordering surface, with physical source/head labels. Existing viewer hooks and owned strict-rank replay can be reused, with declaration-specific phase wording.

## Bounded evidence required

Queue source/head/count ownership and departure; two distinct pending triggers with a real response between them; tapped attacking Arbor cannot also pay a tap cost; surviving physical attackers after a response removes/reorders battlefield entries; actual and forecast current-combat continuation at regular and both extra-combat positions; current-round response kill before damage; positive-depth whole-trial parity; Human current-menu replay and actual writer/DOM protocol.

Simultaneous annihilator sacrifice delivery and general watcher LKI/APNAP remain separate open work. The current passive defender selects its victims; preselecting them before sequential callbacks does not certify a simultaneous event. This packet must not claim general foreign-card or all-combat priority closure merely by queueing the shipped attack abilities.
