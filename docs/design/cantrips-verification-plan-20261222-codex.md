# Cantrips verification plan — 2026-12-22

Parent owner Codex root; Stage2 sole integrator in private worktree. This file
holds parent’s later-stage planning, not an implementation verdict or approved
heuristic. Card research/implementation source ledger: analysis-Cantrips.md.

After review and integration, run baseline analyzer only (no exhaustive
mulligan/value generation). Build frozen PGO, measure candidate vs PINNED Hinata
in one suite_gate cost batch, then all3tiers (standard AND2HG, since cast damage
and Ring loss scale per opponent). ENTRY row counts from regression skill (USER2026-10-10): standard overnight
d0 4x2000, d3 4x400 b10, d5 4x300 b20 until keep-table adoption;
smoke/regression use ordinary comparable sizes, with relevant2HG rows.
This is the prescribed initial suite shape, not trimming a failed cost probe;
never game costgate by reducing counts or using d0 in numerator. Inspect actual
per-game outcomes before filtered accept, never handedit GT.

Cost admission detail: `suite_gate.py --cost` cannot time an unmapped deck.
Prepare provisional uncommitted rows in ALL THREE tiers plus both map entries,
then run `--cost decks/Cantrips` so candidate and pinned Hinata share one batch.
Do not commit/adopt those rows before the gate passes. If it fails, optimize
first and keep the deck absent from every shipped tier; never shrink the
searched rows to change the numerator. Stage4 provider routing check precedes
the baseline analyzer and every timing measurement.

Stage5 needs mismatch-oracle verdict, multi-depth/outlier inspection, actual
viewer surface, heuristic/mining, tiebreak and discard evidence, then independent
Codex-play ~20games on fresh seeds. Parallel agents prescribed, sameCodex,
readcards.json FIRST. Root backup plus verificationworkers fit host4agentlimit;
finish integrator task/standby ownership before allocating slots. Root concrete
goal remains active throughout. Each longprocess waiter+30min/2h status timers.

Particular cases to insist on in review/runtime:
- First AND subsequent cantrip choices, mixed Brainstorm/Ponder/Sleight/Opt;
  hosted breakpoint freshcontinuations can make old first-only comments benign,
  so verify actual repeated decisions rather than infer from comment alone.
- Portent target opponent, proper target-owned shuffle, next-turn draw receipt
  through compressed opponent upkeep or own extra turn, no immediate draw.
- Opt pre-natural-draw upkeep choice; sorcery Preordain stays unavailable there.
- Manamorphose concrete pair chosen before draw, actualselectedline allocation,
  flexible projection cannot pay its own cost or changechosenpair after draw;
  no game-search branching on mana colors.
- Ring alllevels, repeated independent bearer choices, noncopy/zone/control and
  legendidentity, attackloot to searchedM2, per-hit lifeloss notdamage, blocker
  ruleshooks eventhough goldfishno blockers. Galadriel watcherdependency.
- Cast payoff-before-cantrip line retained, lethal casttrigger stops emptydraw,
  real and ApplyPlan match, per-head damage event vs totalgain batching, tokens
  correctname/color/PT/flying/sickness before cantrip resolves.
- Human prompts mandatorydig, each Manamorphose color, target+reorder, bearer,
  Ringlootdiscard, upkeepcast/pass; source art and context accurate.

## USER bucket rule and outstanding quality decision

Latest USER instructions supersede the earlier two-payoff hypothesis. Reserve
ONE threat and THREE TOTAL mana across battlefield/hand, allocating only the
remaining deficit to retained hand slots. Guttersnipe precedes Fiery Inscription,
Talrand is backup. Once both quotas are deployed and the land drop is spent,
every hand slot may hold cantrips/Bolt. When the land drop remains open retain a
useful drop. Use the same allocator for Brainstorm's actual smaller retained
hand, avoiding duplicate lands/payoffs beyond the quota. Fill remaining space
with free/strong cantrips and useful Bolts; if those are unavailable keep a
second payoff, then extra mana. Verbatim USER rulings are in analysis-Cantrips.md.

The private implementation is reviewable at source784260/test97f722; final
receipt explicitly COMPLETE_WITH_ONE_OPEN_QUALITY_REGRESSION. The original Ring
combat test still misses a guaranteed same-turn Bolt kill when Sleight instead
keeps a land to reach three mana from two with the drop spent. USER has been
asked whether proven immediate lethal overrides that floor; no override is
implemented pending the answer. Preserve the original test unchanged. Final
policy adoption/noninferiority remain unestablished; continue independent work.

Cleanup and Ringloot are DIFFERENT sites: count real trace versus cleanup labels;
use best-versus-inverse bounds at unlabelled noncleanup sites BEFORE narrowing.
Owned Ring loot currently retains its full physical-hand fan. Scry kept subsets
remain searched; the prototype narrows their ordering. Human/unpruned choices
stay complete, and every Ponder kept/shuffle receipt must resolve correctly.
Do not treat a flat-order STATUS_QUO_OK or this private prototype as completion
of the required full analysis, quality measurements or final verification.
