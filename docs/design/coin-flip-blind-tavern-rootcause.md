# Coin Flip blind Tavern regressions: selected game traces

The twelve depth-5/budget-20 diagnostics completed on 2026-12-10 with the passive
capture executable from b7c005077. These are four deliberately selected worse
games from the earlier blind study, not a new quality estimate or final ground
truth. Both library and coin search futures are blinded with salt19088743; actual
resolution retains its own tape. Existing user-adopted Tavern defaults remain ON.

| Game index | Seed | Base0/0 | Keep1/0 | Both1/1 | First observed divergence |
|---|---:|---:|---:|---:|---|
|14|881015|4|unwon by8|unwon by8|Bottom choice: Fiery Gambit11 versus Island24|
|32|881033|3|7|7|T1 Gamble for Tavern56 versus holding Gamble|
|123|881124|5|5|unwon by8|T3 both sacrifices Mountain32 to Tavern; base/keep hold it|
|125|881126|4|4|7|T1 Gamble for Tavern57 versus holding Gamble|

For14, the same first seven are rejected and the same second seven are kept in
all arms. The differing bottom already changes the live T1 hand. Base retains
Island24, transmutes Muddle on T3, and uses Fiery Gambit12 plus Stitch48 on T4.
Keep/both retain Gambit11 instead, cast it on T3, transmute on T4, and fail to win
within8. The trace therefore does not support attributing the whole loss to a
later live Tavern sacrifice alone. No mulligan artifact was regenerated.

For32, the live opening hand and T1 draw match. Base casts Gamble19 on T1,
finds Tavern56 and discards Island23; it casts Tavern on T2 and wins on T3.
Keep/both pass after Mountain31, then cast Gamble on T2 for Steam Vents44,
discard Muddle38, and do not find a Tavern until T7. The first changed live
decision precedes any Tavern on the battlefield. Future candidate restriction
or budget allocation can change that tutor evaluation; the trace alone cannot
distinguish them.

For123, all three arms match through T2. At T3 main1, all tap Orchard13 and
create a Spirit; both additionally sacrifices Mountain32 to Tavern56 and gets
no replacement Treasure on the actual tape. It thereafter has too few sources
for the early Stitch line. Base/keep hold the Mountain and later take two extra
turns before winning on T5. This is a concrete live resource loss, but pass is
still a legal plan: LAND_REP restricts sacrifice victims, not the ability to pass.
Its precise cause still requires the larger-budget and candidate evaluation audit.

For125, base/keep cast Gamble19 for a second Tavern57 on T1 and win on T4;
both waits until T3 to cast Gamble, finds Krark30 and discards Thumb26, later
transmutes for another Thumb and wins on T7. Again the first changed live choice
comes before a Tavern is in play.

Full reproducibility data are in
[the result artifact](coin-flip-blind-tavern-rootcause-results.json): exact manifest,
physical opening/bottom identities, first differing phase/actions/board, all
per-game digests, units/timings, trace SHA256s and frozen executable SHA256.
PRIMARY scratch is `build/scratch/codex-coin/blind-rootcause/`. Original gi32
results were preserved after the extension-host heap crash; only the nine
unfinished jobs were resumed, retaining their original seed and game_index.
The resumed batch exited0. A crash interruption is not an engine non-win.

Next: the same twelve jobs at budgets80 and320 (4x/16x), all arms sharing the
same frozen Release executable, profile, salt and max_turns. PRIMARY manifest
`larger-budget-manifest.json`, logs `larger-budget.log`, outputs `larger-wins/`
and `larger-traces/`. This run is diagnostic; its outcome does not automatically
reverse the user-adopted prunes or satisfy final-source convergence.
