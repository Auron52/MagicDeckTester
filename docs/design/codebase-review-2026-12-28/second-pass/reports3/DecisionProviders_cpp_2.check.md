# Check of DecisionProviders_cpp_2x.md and DecisionProviders_cpp_2y.md

Read-only. DP = `src/ai/DecisionProviders.cpp`, TS = `src/ai/TurnSolver.cpp`, MP = `src/ai/ManaPayment.cpp`. Every finding was checked against the code.
Nothing was built, run or profiled, so all speed claims stay unmeasured. "Confirmed" means the code says what the finding says.

## What changes for the reader

1. **2y-1 is overrated. Do not lead with it.** The Five Colour ladder really is dead code, but a later change very probably covers its effect.
   - `MTG_PO_UNLOCK_ORDER` (TS 16986, default ON, 2026-11-18) came a month after the October probe that 2y-1 quotes.
   - A plan that equips Greaves onto a Bloom Tender or Faeburrow in hand is in its domain: `SeqWalkUnlockEquip` TS 14886, `UnlockOrderHasHaste` TS 17005.
     `HasteUnlockedManaOf` credits both dorks; only Deathrite is excluded.
   - If the given order cannot pay, both the enumeration (TS 17553-17640) and the apply (MP 8190 -> TS 17981-18023) try the other orders, nearest first, up to 7 casts.
     That is the "in front if it is a matter of feasibility" half of the ruling.
   - `docs/design/jumbo-apply-drop-order-2026-11-18.md:80` names Five Colour as reached (line 132: 1,000 pairs, 13 digest-only moves, 0 faster, 0 slower).
   - The October draft explained the miss by "nothing rescues the plan: `MTG_PAYABLE_ORDER` admits only rituals, rocks, Treasures and reveals". That is no longer true.
   - **Do this first:** re-run the T4 probe board of `FiveColour.md` section 4 on today's engine. If it wins T4, delete `CastOrderFallbackRanks` for Five Colour
     and correct the comment. If not, answer Q99 and wire it. I infer the fix from the code; I did not run the board.
2. **2y-6, `MTG_GOBLIN_ECHO_DRAW_LAND`: the quoted measurement does not support deletion.** The table is slower / faster against everything OFF.
   This lever read 1 / 0, and the shipped land-drop reading alone read 4 / 1. The lever was therefore the better of the two, not a failed one.
   The better argument is DP 23822: echo is searched now, so the answer only orders two branches. `placeholder-card-reads.md:87` says it was not re-measured with the axis.
   It is an agent's own off lever, so deleting it is reasonable for that reason.
3. **2y-5 touches a rule you reported.** The hold comes from your 2026-08-09 report ("Deathrite only very rarely wants to attack, because it has abilities which are more useful", DP 26869).
   The life-gain clause did lose its purpose when the search dropped that ability on 2026-08-15. Ask you before changing it; do not treat it as a plain bug fix.
4. **2x-4 asks for drafts that already exist.** See below.

## 2x

| Id | Verdict | Evidence and correction |
|---|---|---|
| 2x-1 | confirmed | DP 16188 has a fixed 10; `le_def` is the copy in hand. `th2hg` is a suite row (`test/regression_cases.sh:767`), so the 30-life case is played. The null `tdef` case is a latent crash only |
| 2x-2 | confirmed | Comment DP 19086-19087 and 19099-19101; code DP 19149-19155; retraction in `shard-volley-hold.md`. `sac_is_staged` is only cast to void. DP 19277 contradicts DP 19214 |
| 2x-3 | corrected | The unreachability is right: `volley_lands = n` (DP 19694) leaves `volley_no_land` empty. But `merged-style.md:208` lists "Burn Volley (5)" as proposals waiting for you, so this is **not deletable yet**. Commit 2dfc6cda5 switched the rank ON citing your 2026-10-14 words, while the proposal document still asks which arm you want. Get that one answer first. The S4 tests in `test_burn_discard.cpp` go with the code |
| 2x-4 | corrected | The ties are real (DP 17400-17430; no override in either provider). But drafts exist for **both** decks. `Knights.md:28` calls its eight-card tie "provably free", and the review recommends keeping your order (Q109). For White Knights the one tie that matters is Silverblade (Q121). So the open work is Q109, Q121 and Q125, plus whether "no ties" now also covers order-free blocks. Q111 (move the clauses off `VialProvider`) is open too. DP 17427 and 17429 are the same call |
| 2x-5 | confirmed | DP 17262-17268 counts before any plan test; the result is read only at 17282 and 17318. TS 76256 is on the per-subset path. DP 17360 and 17362 return the same value. Expect a small gain: the loop stops at the first nonland. Low value |
| 2x-6 | confirmed | All six pairs match. `CardHasSubtype` (`SpellEffects.h:13766`) is the same loop plus a land-type fallback that cannot matter for creatures. 70 lines looks high; I would expect about 50 |
| 2x-7 | corrected | Unreachable at defaults: right. The risk note is wrong: both `TurnSolver.cpp` hits (74957, 104947) are **comments**, so nothing there needs checking. The work is in `test_hinata_crackle_count.cpp`, which pins the switch in eight places, one of them for the old estimate path. `MTG_LEGACY_MAGMA` has no code, test or script user. Both are off-switches of adopted changes, so your general ruling (`merged-style.md`, section 6 item 2) applies |
| 2x-8 | confirmed | `IrencragRule()` returns 3 by default (`EngineFlags.h:2253`). The known item already covers the levers; only this site is new. `after` also serves rule 0, so the `MTG_IRENCRAG_NEEDS` switch must go as well |
| 2x-9 | confirmed | Names at DP 20818-20821 and 20975-21002; parameters at DP 21143-21156. Style only. `is_magma` there is `cast_draw > 0`, which is loose, so a shared role helper should use a tighter test |
| 2x-10 | confirmed | DP 21406-21412 and 21051-21070. Few candidates and few sources, so low value |

**Its questions for you:** all four are still marked open in the documents. The Soldiers rule does lack a white check (DP 19004-19014) and has no "second copy in hand" test (DP 19030-19032).
Its proposal defines DEAD as "already on our battlefield", so the second point is by design, not a slip.

## 2y

| Id | Verdict | Evidence and correction |
|---|---|---|
| 2y-1 | corrected | The gate (MP 8572) and the missing override are real. The effect is probably gone; see item 1 above. Value: low-medium until the probe is re-run |
| 2y-2 | confirmed | DP 26678-26769. The result does not use the action beyond `IsOrchardPreCastTap`, and every early exit is `true`. **Correction on where the gain is:** when the filter does refuse a tap, all tests must run, so reordering saves nothing. Computing the answer once per action list is the main gain |
| 2y-3 | confirmed | DP 27691-27862, caller 28050. One more reader: the `MTG_FETCHKEY` block reads `any_unlocks` for `nounlock` (DP 28209-28210), so compute all six colours for that diagnostic too, not only for `MTG_FETCHRANK` |
| 2y-4 | confirmed | DP 29356-29408; callers MP 2975 and TS 19722. The subset loop is skipped when the source has no attack loss, after combat, or when lands cover the need (DP 29358, 29368, 29391). Walls only. Start with the `HasteSources` step |
| 2y-5 | corrected | Code facts right (DP 26942; TS 58642-58645, default ON). It is a rule you reported, so it needs your yes; see item 3 above. The change only matters when the Deathrite has no useful mana to give |
| 2y-6 | corrected | `TRIOME_BESIDE`: right, the choice is recorded at DP 27655 and in 53edc02f6; the tests at `test_boars_fetch_rank.cpp:717-800` go with it. `DROP_LAST`: right, it needs your prune switched off. `ECHO_DRAW_LAND`: right to delete, wrong reason; see item 2. `DropThresholds`: right. The six on-switches have no test or script user (grep agrees), but wait for your general ruling on off-switches |
| 2y-7 | confirmed | `rank_of` (DP 28152-28156) has `untapped` second; the diagnostic tests it sixth (DP 28184-28191). The comment at 28140-28142 states the old order. No play effect |
| 2y-8 | confirmed | I compared the list with `Creature Giving.cod`: the same names, none missing and none extra. The screening bias is inferred |
| 2y-9 | confirmed | `TurnSeq()` adds extra and free turns (`GameState.h:984`), and the stamp uses it (`SpellEffects.h:34794`). Declined suspends are stored as -1 (`SpellEffects.h:34466`). Every other timing reader in the grep uses `TurnSeq()`. Both effects are rare |
| 2y-10 | confirmed | Blocks match. Two limits: Vampires keeps a running list of legends and Goblins already has two lambdas, so the legend helper is not a plain swap at 28864 and 24076. Storage Lands cuts its list to one entry after counting; keep that |
| 2y-11 | confirmed | Creature Giving ends on `a < b` (DP 26172); Five Colour walks hand order (DP 27293, 27310) and its last key can tie (27337-27351); both Dragonstorm storage lands get rank 2 (DP 22697). Known pattern (`merged-bugs.md:231-234`) |
| 2y-12 | confirmed | Rows checked in the code. The `MTG_CG_ORDER` row is already in `merged-style.md:65`. Reword the 27384-27394 row after the 2y-1 probe |

## Not checked
- Speed of any item, and how often the rare cases occur.
- The line-saving totals, except where noted.
- DP 21655-22590 (Dragonstorm), which report 2x did not reach, is still unread.
