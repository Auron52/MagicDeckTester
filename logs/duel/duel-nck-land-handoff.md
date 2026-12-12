# duel-nck-land handoff (2026-12-12 ~20:00 UTC; nck landing agent -> next agent / parent)

Worktree `.claude/worktrees/duel-nck-land`, branch **wip/duel-nck-land** (pushed). Scratch `N=build/scratch/duel/nckland`.
Read `docs/design/duel-nc.md` 6.9 and 7.7 (written by this agent) first.

## Done (commits on wip/duel-nck-land, rebased on origin/feature/control-mode cbdbc50d1, no merges)
- 797d09969 nck (2ee0e2a3e rebased: clean, no conflicts with always-sweep / HEX) + 33c55799e old handoff.
- 6c2bfeebd the DuelWire.cpp hunk of afd6e7c7f ONLY (`public_known` in CardToJson / CardFromJson).
- 38ab958ba K > 1 in the split viewer process: `Half()` makes K forecasts (Peer::ForecastInto fills `fck`; RemotePeer and
  the emulated scratch forecast all K from ONE export) and sets nck::t_k / t_sample around RunDuelTurn as RunDuel; human
  side K = 1; `nc_k` / `nc_known` in SideToJson / SideScalarsFromJson; PublicExport seat 0 `known_hand` / `known_top`
  (public hand cards + revealed top) put back by ImportScratch under t_nc_known (unit test: scratch DeterminiseSample ==
  in-process, every k); manifest `a_nc_k` / `b_nc_k` (one side's K; each side's window K follows its own K unless
  `fov_window_k` is named).
- 79b517020 ROOT-KEY FIX: an Aura target that is a card of the side's own library at the root is keyed by NAME
  (fetch + Utopia Sprawl on the fetched land had a different @number per sample and was dropped at K > 1); fetch_target
  and land_face in the key. K = 1 untouched. Unit test.
- d37880eb4 duel-nc.md 6.9 (A/B, gates, traced flips) + 7.7 status; 7.2 step 4 updated.

## Gates (binary N/bin = 79b517020, src tree e4f151aed): ALL PASS
units 4677/4677; identity 23/23 vs nc/landid; K=1 nc_known off smoke 21/21 == N/refHX (c11fix7/binHX = cbdbc50d1 src);
K=1 nc_known on 21/21 == refHX; split == inproc 7/7 (N/parity, 5 at K=4, 2 at K=1), 0 gaps. Build and runs were done
DIRECTLY (2 jobs / 2 threads, nice, MTG_RSS_CAP_GB 4-5), not via box_lane: the lane was head-of-line blocked by the
telepathy agent's identity job (`--slots 2 --cap-gb 8` = 18 GB MemAvailable needed, ~7 GB free) holding queue.lock
with slots 1-2 idle. Windows CI run 49010491176 (38ab958ba..79b517020) was in progress at handoff (watch log
N/ci_49010491176.log).

## A/B numbers (nck/ab vs nc/ab4; `python3 build/scratch/duel/nck/rep.py build/scratch/duel/nck/ab/batch.err.iter1 build/scratch/duel/nc/ab4/batch.err`)
- NK (K=4 both sides, nc_known off), 1195 pairs (final): ALL 41.2 -> 39.7 (-1.5, se 1.2), 100 ->EE / 118 ->opp; non-burn
  -1.8 (1.4); burn 0.0; CPU x4.38 total, EE own turn 56.4 vs 7.7 s (x7.3). critter -13.6, cyclone -11.7, merfolk -10.0,
  landfall -8.5; giants +10.0, snow +6.9. INVALID as a K verdict: measured with the root-key defect (59% of EE candidates
  dropped; K=4 changed EE's T1 in 31% of duels; 6/6 traced flips diverge at EE's T1 fetch-vs-hand-land; cyclone
  e023_g10 K=4 played NO T1 land).
- NA (K=1, nc_known on), 1184 pairs: ALL 41.4 -> 41.9 (+0.5, se 0.5), 18 ->EE / 12 ->opp, CPU x1.05; elementals -3.3
  the only deck below 0. 13 NA pairs missing, all EE seed e058 (list in 6.9); they are in the A/B's serial tail (main
  batch PID 3607437, marker nck/ab/DONE; parent's nck/tail_split.sh -> nck/ab_tail/DONE had not started). When they land,
  re-run rep.py and update the NA table in 6.9.

## Running jobs (agent-owned; all setsid, ppid 1)
1. gates.sh PID 3925641 -> now running the flip check `N/asflip` (58 jobs: L1 = K=1, LA = EE-only K=4 via a_nc_k=4
   b_nc_k=1, nc_known on; the 27 always-sweep ->opp keys from c11fix5 (N/as_opp_keys.txt) + merfolk e049_g06n, e064_g11;
   the two merfolkturns e058/e073 keys are last and may be very slow at K=4). Output N/asflip/batch.err, marker
   **N/asflip.DONE** (and N/asflip/DONE). Est. several hours at 2 threads.
2. post.sh PID 3928155 -> `N/smoke4` (fixed K=4 on the 21 cand11 smoke duels, MTG_DUEL_NC_K=4), marker **N/smoke4/DONE**.
3. post2.sh PID 3932018 waits for smoke4/DONE -> `N/fx` (the six fr1 keys at K=4, nc_known off, fixed binary, traced,
   MTG_NCK_TRACE=1), marker **N/fx/DONE**.
4. gh run watch 49010491176 PID 3958589 -> N/ci_49010491176.log (rc= at the end).

## Remaining, in order
1. smoke4: compare EE `[nc-k]` stats with nck/smoke4 (old: 309 cands, 55% dropped, T1 changed 4/21). Partial at 19:55:
   58 cands, 47% dropped, T1 changed 0/6. Drops remain: find the cause in fx's `[nc-k]   cand ... wt:` lines (-1 =
   absent on that sample). Expected legitimate cause: root actions casting a card drawn mid-plan (Enchantress's
   Presence / cantrip draws) -- a named drawn card IS sample-specific. Any other sample-specific key part (a number, a
   heuristic land) is a defect like the @-number one: fix in NcK.h RootKey/TargetKey.
2. fx: `python3 N/trdiff.py N/fx/tr ...` is for two arms; for fx compare T1 lines against N/fr1/tr K1/K4 traces by hand
   (fx is on the always-sweep base, so only T1 is comparable). Does K=4 now keep fetch + Sprawl (critter e068, merfolk
   e063) and play a T1 land in cyclone e023?
3. asflip: per key L1 vs LA winner (EE = A). Report how many of the 27 always-sweep ->opp keys and the 2 HEX keys LA
   (EE-only K=4) turns back to EE wins, and how many it newly loses. Note: L1 is the landing default (nc_known on), so
   L1 should mostly reproduce the ->opp losses; check that first.
4. Update duel-nc.md 6.9 / 7.7 with 1-3 and the final NA pairs; commit, push wip/duel-nck-land (never feature/control-mode).
5. Questions for the USER (via the parent): K default (K=1 vs K=4) once a VALID K measurement exists -- the NK A/B must
   be re-run on the fixed binary (big run, BOX.lock; suggest both-sides K=4 AND an EE-only arm, since K for the opponent
   strengthens the opponent too). Per-sample budget likewise.

## USER rulings (verbatim, from the previous handoff and the brief)
- "it seems to me that our sampling should align with the sampling we do for the library. So, in other words we sample all unknown cards at once a certain number of times in order to make our decisions."
- "How does one potential future make sense for our decision making? Doesn't that risk relying fully on one situation? So for example, if against a deck with sweepers you might sample a hand with none and assume you can go wide, but the real hand has sweepers. Probably the reason this hasn't caused that much trouble yet is because we knew the opponent's hand?"
- "we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts under uncertainty."
- "I mean granted assuming their library could also cause some issues, but assuming the hand is even worse." (coordinator: stratify/antithetic on the hand, unbiased, never "assume the worst")
- "We should probably still sample the library somewhat, but if we are already doing hands we could just do the library at the same time." (joint sample; stratification on the hand only; library sampled within each sample)
- "The only tricky thing that a real player does that I'm not sure we can fully include is the idea of "if they had this they would have played it previously". That is usually to see with lands when none were played and sometimes with counterspells or something of that nature. Also note that what we see from discard or other things that reveal the opponents hand should be remembered and not resampled."
- "The didn't counter case would be more often for if you played something important (rather than insignificant) and they could have payed a certain counterspell (say a 2-mana one) and chose to waste the mana instead. You don't know so much when they spend it on something else and even then it would only apply to the cards they held at the time. I agree, even then, that it should be a weighting against certain cards rather than a full dismissal of them. There is a similar case for sweepers. It wouldn't be expected to hold them back in the face of a large board, particularly with multiple. If they held it back, it usually means they don't have another for after. This inspires less confidence than the counterspell case, though. Usually wasting your counterspell mana (rather than casting the counterspell) is only worth it if you prevent them from casting something important. (i.e. they hold back their spell to avoid your counterspell) So what that means if that if you tapped out for something relevant and they didn't counter and didn't spend their mana in some other way they probably couldn't counter it."
- "What I meant more was holding a sweeper to wait for more creatures to drop is not usually a good idea if you have 2. So, if they held back it gives some evidence to the one they cast being the only one they had." (replaces "swept and kept going")
- "Particularly if holding back puts their life total at risk by waiting."
- "i.e. If they have to risk lethal lines from your aggressive deck (say though lord pumps) that makes it very unlikely they have another."
- "We do need the duel-viewer to act the same as normal play."
- K / per-sample budget: "The last item should not be a question yet." (until the nck A/B is analysed)
- Brief rules: land with default K=1 and nc_known ON (sound fix; a play change validated by its A/B); K>1 and the
  per-sample budget are USER-owned -- present K=4 vs K=1 with numbers as a question, never change the default.

## UPDATE 2026-12-12 ~22:45 UTC (agent duel-nck-k): steps 1-4 of "Remaining" DONE
- smoke4 / fx / asflip analysed; a second defect fixed: **64eca3393** (a playable candidate with no win on a sample was
  scored absent and dropped; `RootFilter::admitted` + `nck::SampleValue`; unit test). Gates (bin2): units 4678/4678,
  identity 23/23, K=1 smoke 21/21 x2 byte-identical to the landed binary, split == inproc 7/7. fx2: drops 3%, 0 absent.
- asflip: L1 loses 26/29; EE-only K=4 turns 15 of them into wins, 0 new losses (selected keys: not a verdict).
- Final NA (nck/ab/DONE): 1195 pairs, +0.5 pp (se 0.5), 18 ->EE / 12 ->opp, CPU x1.03.
- duel-nc.md 6.9 / 7.7 updated.
- RUNNING: the valid K measurement, chain `build/scratch/duel/nckK/chain.sh` (PID 4002274, setsid), waits for
  ee_defence/parent_chain.DONE then BOX.lock; arms K1 / K4 / KE (3597 jobs); markers nckK/ab/DONE | nckK/ab/STOPPED;
  logs nckK/chain.log, nckK/ab/loop.log; report `python3 build/scratch/duel/nckK/rep.py build/scratch/duel/nckK/ab/batch.err`.
- Remaining: 64eca3393 to feature/control-mode (parent); the nckK report -> the USER's K question.
