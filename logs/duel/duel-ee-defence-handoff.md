# duel-ee-defence handoff (agent #1 -> next agent), 2026-12-12 ~13:10 UTC

Branch `wip/duel-ee-defence` (worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel-ee-defence`, based on
feature/control-mode 8a4555b9a). WIP commit **6affb9fc5** (code + unit tests, **NOT YET COMPILED**). Scratch:
`/workspaces/MagicDeckTester/build/scratch/duel/ee_defence/`. Build dir: `build/wt/duel-ee-defence` (a clone of the
cand11-fx7 build dir, src identical to the tip; GameState.h was backdated because its tip diff is comment-only, so only
DuelChannel.cpp + the edited files rebuild). Do NOT push feature/control-mode; the parent lands.

## 1. USER rulings (VERBATIM)

* 12-12 (the task): "Another comment on Enchanted Evening. The combo can be used defensively. Removal cannot hit any
  enchantment creature with Parallax Wave and Opalescence out because you can exile in response and after exile parallax
  wave to bring it back. Even sweepers are not capable of fully wiping the board, because Parallax Wave can guard other
  enchantments leaving only the two cards Parallax Wave and Opalescence on board. Since Opalescence is not a creature a
  creature sweeper will only kill Parallax Wave in this situation. Also, with two Parallax wave one can defend the other."
* 12-12 follow-up 1: "So they aren't particularly weak against burn in that way. The only way the deck is weak against
  burn is in taking face damage. Also note that Searing Blaze can be confounded this way."
* 12-12 follow-up 2: "You can't exile Auras because they aren't creatures."
* 12-12 follow-up 3 (Aura clarification): "There are no auras in Enchanted Evening except land auras and those aren't
  relevant since when they become creatures (such that parallax wave could target them) they immediately die. The aura
  thing only matters for opponents and there is it is usually a good thing."
* Q4: "...landing Parallax Wave on T3 isn't too unusual and by T4 would be pretty common. Almost no creature deck can win
  through an early parallax wave that is followed up properly. (either by Opalescence or by Enchanted Evening
  shenanigans."
* "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts
  under uncertainty."
* "Q5: It should look at what it thinks the best play is, but then adjust to what I actually do."
* "We do need the duel-viewer to act the same as normal play."
* "Always sweep makes sense for any opponent creatures."
* "Delete, don't lever."

Coordinator's asks from the follow-ups: include burn / modernrwburn / onedropburn in the check and the A/B; report per
burn deck how much of EE's loss is face damage vs lost board / combo pieces; check (a) the engine puts an opponent's
Aura in the graveyard and does not return it, (b) EE's search scores that, (c) an Aura is never a Wave target.

## 2. Rules write-up (mtg-rules skill; CR 602.2b, 607.2a, 400.7, 603.6, 608.2b, 610.3c, 704.5m)

Parallax Wave: "Remove a fade counter: exile target creature" (the counter is the COST, CR 602.2b; instant speed, no
{T}); "When this leaves the battlefield, each player returns all cards they own exiled with it" (a linked ability,
CR 607.2a; the leave trigger is a CR 603.6c leaves-the-battlefield trigger). Opalescence: each OTHER NON-AURA enchantment
is a creature with P/T = MV, so under it the Wave (4/4) and EE's other enchantments are creatures and Wave targets;
Opalescence itself is not a creature; Auras never are.

* **(a) Targeted removal on an enchantment creature X.** In response, Wave exiles X (one counter; X linked). The removal
  has no legal target and does not resolve (CR 608.2b). Then (same window or later) the Wave exiles ITSELF (one more
  counter): it leaves, its trigger returns everything linked -- X and the Wave itself (exiled with itself) -- as NEW
  objects (CR 400.7): the Wave with five fresh fade counters, X with no counters/damage. The blink can also be done in
  the same response (exile X, then the Wave, both resolve before the removal): the removal still fizzles because X is a
  new object. Needs counters >= targets + Grove enablers + 1. **Targeted Wave:** the Wave self-exiles in response (it
  returns fresh; the removal fizzles); a second Wave may exile it instead (held until that Wave leaves).
* **(b) Creature sweeper.** In response, the Wave exiles our other enchantment creatures (linked). The sweeper kills the
  Wave (a creature) and nothing else of ours that matters -- Opalescence is not a creature and survives. The Wave's leave
  trigger returns the exiled cards. A sweeper that does NOT kill the Wave (Pyroclasm 2 vs a 4/4) leaves them exiled
  until the Wave leaves (a later blink / fading). Destroy-all-enchantments (Reverent Silence) also takes Opalescence:
  saved creatures return as non-creature enchantments.
* **(c) Two Waves.** vs a sweeper: Wave A exiles the others AND Wave B; the sweeper kills A; A's trigger returns B (fresh
  five) and the rest. (B exiling A first would return A's holdings at once -- before the sweeper.) vs targeted removal on
  B: A exiles B (or B self-blinks). A Wave exiled by another Wave returns ITS OWN linked cards immediately (its own leave
  trigger) -- a cost if it was holding opponent creatures.
* **Constraints.** Fade counters (each activation one; the blink refunds to 5). Sterling Grove: our other enchantments
  have shroud, which binds our own Wave too (CR 702.18a): the Grove must be exiled first (it returns with the rest); with
  a Grove out the opponent cannot target them either, only the Grove. Summoning sickness: a returned permanent is a new
  object, but on the OPPONENT's turn it is under our control continuously from our next turn's start, so it attacks
  normally next turn. Auras: an Aura on a creature the Wave exiles goes to the graveyard as an SBA (CR 704.5m) and does
  not return; EE's only Auras are land Auras (Utopia Sprawl / Wild Growth) whose lands die as 0/0s once animated, so this
  is only ever an opponent's loss (a gain for EE).
* **Searing Blaze** (two targets: a player and a creature that player controls). If the creature becomes illegal (exiled,
  or blinked into a new object) the spell still resolves for the legal target (CR 608.2b): the player half (1 or 3
  damage) is dealt, the creature half is not. Only when every target is illegal does it not resolve.

## 3. Suite decks with removal / sweepers that hit EE (scan: `ee_defence/removal_scan.py` -> `removal_scan.txt`)

* **burn:** Lightning Bolt 4, Searing Blaze 4, Searing Blood 4, Shard Volley 4 (Skullcrack face only).
* **modernrwburn:** Lightning Bolt 4, Lightning Helix 1, Rift Bolt 4 (suspend), Skewer the Critics 4, Searing Blaze 3.
* **onedropburn:** Lightning Bolt 4, Chain Lightning 4, Fireblast 3, Skewer 4, Rift Bolt 4, Needle Drop 2, Grim
  Lavamancer 3 (ACTIVATED ability: no window opens for it).
* **giants:** Lightning Bolt 4, Pyroclasm 2 (sweeper, 2 dmg), Surtland Flinger (attack trigger).
* **dragons:** Lightning Bolt 4; Scourge / Dragon Tempest / Glorybringer are triggers (no window).
* **antilife:** Swords to Plowshares 3, Reverent Silence 4 (destroy all enchantments: Opalescence dies too).
* **mill:** Fatal Push 2, Drown in the Loch 4. **snow:** Skred 4. **merfolk:** Sink into Stupor 2 (bounce).
* **pd:** Rolling Earthquake 4 (X sweeper), Pyrohemia (activated, no window). **galadriel:** Crackle with Power (divided).
* ETB-trigger removal (no EE answer at EtbTrigger yet): Fury (elementals), Massacre Wurm (creature_giving), Voracious
  Hydra / Gargos (hydras), Apex Altisaur (stompy), Ulamog cast trigger (cyclone). Toxic Deluge is goldfish_inert.
* Burn / Dragons / Giants duel providers have `SearchesFixedBurnTargets() == true`: their Bolt-class spells carry the
  target in the FIXED-BURN PIN (`StackEntry::tutor_target`, card numbers), not `StackEntry::targets`.

## 4. Audit verdict (code reading of the tip; empirical probe pending, section 6)

* **(a) vs burn-class spells (Bolt, Chain Lightning, Skewer, Fireblast, Helix, Shard Volley, Rift Bolt): UNFINDABLE at
  the tip.** EE's AfterCast menu (EnchantedEveningDuel.cpp) read only `StackEntry::targets`; a pinned Bolt has none, so
  it fell to the mass-threat branch and got NO save option. Index-targeted removal (Swords, Fatal Push, Skred, Searing
  Blood, Sink into Stupor) WAS answered (exile or blink, searched, pass offered) -- the WP10b unit test built Bolt with
  index targets, which is why it passed. This is the main defect behind "EE ~9-11% vs burn".
* **(a') targeted Wave: UNFINDABLE** ("a Wave is a target: not answered here"). **(c) two Waves: UNFINDABLE** (Waves
  dropped from every target list; only the first Wave that could act was offered).
* **(b) sweepers:** findable for damage sweepers (Pyroclasm, Rolling Earthquake) with one Wave. **Reverent Silence:
  UNFINDABLE** (Opalescence, a non-creature, was in the threat list and made every save sequence illegal). Two Waves vs a
  sweeper: the other Wave was never guarded.
* **Searing Blaze: UNFINDABLE** (pinned; and any spell with a player target returned early, EED:714 in the stack doc).
* **Always-sweep pre-empts the save.** With the opponent controlling a Wave-targetable creature, GenericWindow takes the
  first wins_ties option (the loop sweep) UNSEARCHED; the loop sweep does not touch our targeted creature, so the
  removal then resolves on it. (Also a pinned Bolt at the Wave was not seen by LoopSweepOption: the blinked Wave keeps
  its card number, so the Bolt would hit the "new" Wave.)
* **In-process vs split:** the split runs the same GenericWindow + menu in Y's process on a scratch import (DuelSplit.inc
  LocalPeer::Window); the wire carries `tutor_target`, so the pin is visible there. The reply carried countered /
  spell_targets but no pin change -> added `spell_pin` (see fixes). Verify with `"proc":"peer_fb"` duels vs in-process.
* **Opponent's modelling of the defence: NONE.** X's own-turn search (TurnSolver/AIEngine) sees EE's projected board as
  passive: a Bolt at an EE creature is scored as killing it; nothing reads EE's Wave as a response (grep: no Wave /
  fade-counter read on the opposing side in the search; DuelBase.h R2-40 opens the creature-target axis without it).
  Effect: the opponent may waste burn on a protected creature (good for EE in the sim, unrealistic). A fix (X's search
  predicting the fizzle when EE has a live Wave + Opalescence with counters and the target is Wave-targetable) is a
  modelling change of the OPPONENT's play: surface to the USER as a question with numbers, do not adopt unilaterally.
* **Auras:** (c) never a target -- FadeExileTargetLegal requires a creature, Opalescence never animates Auras. (a)
  FadeExilePermanent runs SweepOrphanedAuras: an opponent's Aura on an exiled creature goes to the graveyard and is not
  linked, so it does not return. (b) the window scorer plays the resulting state, so the Aura's loss is scored. Unit test
  added (Rancor on Goblin Guide; Utopia Sprawl never in FadeExileLegalTargets).

**Mapping to docs/design/duel-stack-priority.md (cbdbc50d1) gap #8** ("no Wave save at EtbTrigger, and a spell targeting
a Wave is not answered"): the targeted-Wave half is fixed here (self-blink + other-Wave options). The EtbTrigger half is
NOT done (EE's menu still returns at EtbTrigger except the loop sweep: Fury / Massacre Wurm / Voracious Hydra / Apex
Altisaur ETBs are unanswered). Its Searing Blaze row (EED:714 returns on a player target) and the section-6 row "Searing
Blaze's creature half dodged" are fixed here. Activated-ability removal (Grim Lavamancer, Pyrohemia) needs a new window
(structural, WP-S1/S2 in that doc).

## 5. Fixes (WIP commit 6affb9fc5, unbuilt)

1. `EnchantedEveningDuel.cpp`: `SpellTargetsOf` reads StackEntry targets AND the fixed-burn pin; `OwnOf` keeps Waves;
   `SaveSeq` returns optional and takes `self` (a targeted Wave must blink; its blink counts as a save); `own_saves`
   offers EVERY live Wave as actor (no break), the exile-only form not offered for a targeted acting Wave; AfterCast:
   all-ours with a player target too (pinned only) -> Counter::None + `drop_spell_targets`; mass threat keeps other
   Waves, drops non-creatures (Reverent Silence fix); `LoopSweepOption` pin-aware (Graveyard when every target is
   blinked/exiled, drop for Searing Blaze, no remap for pins); `sweep_then`: every Wave save also offered after the loop
   sweep, flagged wins_ties.
2. `DuelResponse.h`: `Option::drop_spell_targets`. `DuelChannel.cpp/.h`: `duel::DropPinTargets` (pin first -> -3, second
   -> -2 for dropped numbers; ResolveFixedBurnPin then hits only the rest).
3. `DuelRunner.cpp` GenericWindow: `drop_now` applied in the probe continuation and to the real spell; under always-sweep
   with >1 wins_ties options the choice is SEARCHED (pass and unflagged options score worst; `sweep_choice`), one option
   stays unsearched as before. Log tag " always-sweep forced (variant searched)".
4. `DuelSplit.inc`: window reply carries `spell_pin` when the pin changed; ApplyWindowResult applies it.
5. Tests appended to `test/unit/test_duel_wp10b.cpp` ("Duel EE defence ..."): pinned Bolt (a), targeted Wave (a'), two
   Waves targeted (c), Rolling Earthquake X=4 with two Waves (b,c), Searing Blaze drop (incl. the no-drop defect),
   always-sweep combos, Auras, Reverent Silence.
   NOTE: the last edit (mass-threat CreatureNow filter + Reverent Silence test) was made while build b1 was queued but
   before ninja started, so b1 should include it; check `b1/build.log` compiles EnchantedEveningDuel.cpp after 13:05.

## 6. Running jobs (all setsid, ppid 1)

* **build b1** (PID 3861409, `ee_defence/build1.sh b1`): lane build of mtg + mtg-test in build/wt/duel-ee-defence, then
  `mtg-test -tc='Duel*'`. Output `ee_defence/b1/{build.log,status.txt,units_duel.log,mtg,mtg-test}`; marker `b1/DONE`.
  Expect compile errors possible (code never compiled). Fix, rebuild with `bash ee_defence/build1.sh b2` (setsid).
* **probe0** (PID 3858410): 12 baseline duels with the TIP binary (`ee_defence/mtg.base` = c11fix7/binHX, sha 5eb2a27c):
  4 each of burn / modernrwburn / giants, log on. Output `ee_defence/probe0/batch.err`; marker `probe0/DONE`. Expect:
  window lines `window after-cast: pass` (or the loop sweep) when a Bolt targets an EE creature -- i.e. no save offered;
  grep `after-cast` and the Bolt targets in the game logs to confirm the defect empirically.
* **base A/B arm BS** (PID 3862033, `ee_defence/ab/ab_bs.sh`): queued on BOX.lock (behind the nck A/B and others), then
  `ab/arm.sh BS mtg.base 20` over `ab/BS.json` (599 NC duels: burn, modernrwburn, onedropburn, giants, dragons, antilife,
  mill, snow, pd, merfolk; jobs = c11fix7 LD.json's for those decks). Output `ab/BS/`, log `ab/ab.log`, markers
  `ab/BS/DONE`, `ab/BS.ALL.DONE`. cwd = the clean duel-cand11-fix7 worktree, cards = base9/cards.json (as c11fix7).
* Lane note: two duel-telepathy lane jobs were holding all 4 slots at 13:05; probe0 and b1 were waiting for admission.

## 7. Remaining steps, in order

1. Wait for b1; fix compile errors / failing `Duel*` units (existing WP10b/WP10e tests must still pass: labels of
   one-Wave saves are unchanged). Then full units (`mtg-test`, lane 2 slots).
2. Read probe0: confirm the baseline defect (Bolt at an EE creature, no save). Optionally re-run the same 12 with the new
   binary and compare the `window after-cast` lines.
3. Gates: identity (goldfish/control 23/23) = `mtg --batch build/scratch/duel/wp9/identity/manifest.json --threads 2
   --cards-json build/scratch/duel/base9/cards.json` vs `build/scratch/duel/nc/landid/*.wins` (copy the shape of
   `build/scratch/duel/c11fix7/gates/chain.sh`). Split parity: a few EE-vs-burn duels with `"proc":"peer_fb"` vs
   in-process, digests equal.
4. A/B new arm EV: `ab/EV.json` (same 599 jobs). Write `ab/ab_ev.sh` like ab_bs.sh with the new binary (copy it to
   `ee_defence/mtg.ev` first), flock BOX.lock, ONE process at a time. Report per deck with
   `python3 build/scratch/duel/c11fix7/ab/pair8.py`-style pairing (copy and point A at ee_defence/ab/, tags EV BS):
   n, base%, new%, d pp, se, flips, cpu.
5. Burn loss split (face damage vs lost board / combo pieces) per burn deck: needs game logs of EE losses (log:true
   writes into the arm dir; see what probe0 produced) -- count damage to EE by source (burn to face, combat, own
   fetch/shock life) and EE permanents killed by burn, base vs new.
6. Commit fixes in small commits (menu / driver / split / tests), push wip/duel-ee-defence, report. Open items to
   surface to the USER: the opponent-side modelling of the defence (section 4), EtbTrigger saves (stack doc gap #8),
   activated-ability removal windows (Grim Lavamancer, Pyrohemia).

## 8. Update 13:3x UTC: build b1 DONE

b1 built cleanly (389 objects recompiled; the generated headers were not restat-clean). `mtg-test -tc='Duel*'`:
183/183 passed (5490 assertions); the 8 new "Duel EE defence" cases all pass, and so do the old WP10b/WP10e cases.
So step 1 of section 7 is done except the FULL unit run. The new binary is `ee_defence/b1/mtg` (copy it to
`ee_defence/mtg.ev` for the EV arm); mtg-test is `ee_defence/b1/mtg-test`. Commit 6affb9fc5 is now built and tested.

## 9. Agent #2: gates PASSED on b1 (sha256 453e4dbf...; = ee_defence/mtg.ev), 2026-12-12 18:21 UTC

* No code change since 6affb9fc5; it compiles clean (only pre-existing warnings).
* Full units (`mtg-test`, lane 2 slots): 4677/4677 cases, 3,732,822 assertions.
* Identity (goldfish/control, wp9/identity vs nc/landid): 23/23 identical.
* Split parity (4 EE duels vs burn e002_g01 / e004_g00n, modernrwburn e001_g04, giants e000_g13; NC on): peer_fb vs
  inproc 4/4, split vs inproc 4/4, split vs peer_fb 4/4 identical, no gaps, no failures. (None of them opens a save
  window, so the new `spell_pin` reply field is exercised only by the unit tests.)
* probe1 = probe0's 12 duels on the new binary: 12/12 byte-identical (winner, round, both digests). No burn spell in them
  targets an EE permanent; no `from=B` removal message in any of them.
* Outputs: `ee_defence/gates/{units.log,identity_result.txt,split_result.txt,run/batch.err}`, script `ee_defence/gates.sh`.
* BS arm DONE (parent chain, 20 threads outside BOX.lock, 15:05-17:08 UTC, 599/599). EV arm started 18:22 UTC (parent
  chain `ee_defence/parent_chain.sh`, marker `ab/EV.ALL.DONE`). Report: `python3 ee_defence/ab/pair.py EV BS`; burn split:
  `python3 ee_defence/ab/lossplit.py BS EV`.
* BS burn split (EE losses; opponent damage events to EE's face; EE permanents the opponent removed):
  burn 47 losses: 59% noncombat face damage / 41% combat, 3 EE permanents removed in 60 duels;
  modernrwburn 57 losses: 75% / 25%, 0 removed; onedropburn 57 losses: 75% / 25%, 0 removed;
  giants 23 losses: 39% / 61%, 3 removed; dragons 28 losses: 34% / 66%, 0 removed.
  => against burn EE loses to damage, not to lost board or combo pieces (USER: "The only way the deck is weak against
  burn is in taking face damage"). The burn decks' search almost never aims a burn spell at an EE permanent at all.

## 10. Agent #2: A/B EV vs BS, the Grove regression fix, rebase (2026-12-12 ~21:00 UTC)

* **A/B (EV = b1 = 8bbd40145 src, BS = tip binHX; 599 paired NC duels, same jobs; parent chain, 20 threads each):**
  `python3 ee_defence/ab/pair.py EV BS`: ALL n=599 34.7% -> 34.7%, d = +0.0 pp, se 0.0, flips 0/0, 598/599 byte-identical,
  cpu 0.95. Every deck +0.0 (antilife 16.7, burn 21.7, dragons 51.7, giants 61.7, merfolk 25.0, mill 40.0, modernrwburn
  5.0, onedropburn 5.0, pd 56.7, snow 64.4; 59-60 each). Play-neutral on this sample: the defence is a completeness fix
  that the opponents' play rarely reaches.
* **Why so rare (burn split, `lossplit.py`, identical for BS and EV):** EE's losses to burn are damage. Noncombat face
  damage is 59% (burn) / 75% (modernrwburn) / 75% (onedropburn) of the opponent damage events, the rest combat; the burn
  decks removed 3 EE permanents in 180 duels (burn: Sterling Grove, Parallax Wave; 0 for the other two). The burn decks'
  search almost never aims a spell at an EE permanent. New windows the pin read opened in EV: burn e073_g14 (2) and
  e083_g14 (1), plus antilife e080_g05 -- the search chose pass in each (keys tied).
* **Regression found and FIXED (9c5790f46):** the creature-only mass-threat list also dropped a threatened Sterling Grove
  that is no creature (no Opalescence), and with it the Grove's sacrifice-for-tutor answer. EV vs BS: antilife e009_g06
  (BS sacrificed the Grove in response to Reverent Silence; EV let it die; same result B4) and six more antilife windows
  (BS offered 2-4 Grove options and passed). Fix: such Groves go to `own_saves` as `extra_groves`; unit test added. b2
  (pre-rebase fix build): Duel* 184/184, full units 4678/4678; the 3 save-window duels (antilife e009_g06, burn e063_g16,
  e083_g14) x inproc / peer_fb / split all identical, and e009_g06 is back to BS's digest. Arm E2 = b2 on the 60 antilife
  duels (lane) checks the rest: `ab/E2/`, `python3 ee_defence/ab/pair.py E2 BS` (antilife rows only).
* **Split observation (not caused by this change, as far as I can tell):** burn e083_g14 round 4, the after-cast window
  (pass chosen, one option): its LIFE leaf key is -2 in-process but +1 in peer_fb / split (3 life, one burn spell), for
  pass and option alike; choice and game identical. The pin is on the wire both ways (DuelWire.cpp 779/825). The window
  is new (BS never opened it), so this split/in-process leaf difference was not reachable before. Repro: job
  `G2__burn__e083_g14__{inproc,peer_fb}` in `ee_defence/g2/g2.json`.
* **Rebased** onto origin/feature/control-mode 0904b0fa6 (the nck landing: Card.h, DuelChannel, DuelSplit, DuelWire ...),
  no conflicts. Pre-rebase tip kept as local branch backup/2026-12-12/duel-ee-defence-pre-rebase. Pushed
  wip/duel-ee-defence 9c5790f46. Gate chain b3 on the rebased tree: `ee_defence/gates3/chain.sh` (build1.sh b3 + Duel
  units, full units, identity 23 + split parity 7 duels x 3 arms); marker `gates3/ALL.DONE`.
* **b3 is VOID.** The cloned build dir's CMakeCache kept `CMAKE_HOME_DIRECTORY` / `MagicDeckTester_SOURCE_DIR` =
  `.claude/worktrees/duel-cand11-fx7` (clone_build.py rewrote only `duel-cand11-fx7/` WITH a slash). The rebase changed
  CMakeLists.txt, ninja re-ran CMake, and b3 was compiled from the cand11-fix7 tree (29f08f679: no EE defence, no nck):
  its mtg-test lists 0 "EE defence" and 0 "duel NC K" cases, so its gates3 "passes" mean nothing. b1 / b2 / mtg.ev were
  built BEFORE any CMake re-run, from the rewritten paths, and do contain the change (their mtg-test lists the 8 / 9 EE
  cases). Fixed: the two cache lines now name duel-ee-defence (bad copy `ee_defence/CMakeCache.bad.txt`); b4 rebuilds
  with `./build.sh` (MTG_BUILD_JOBS=2, lane) -- `ee_defence/gates4/chain.sh`, markers `b4/DONE`, `gates4/ALL.DONE`.
  Any other build dir cloned with clone_build.py has the same trap.
* E2 (b2, antilife 60) vs BS: 60/60 byte-identical, +0.0 pp.
