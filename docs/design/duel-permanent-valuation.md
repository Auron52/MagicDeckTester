# Duel permanent valuation: owner value (measured) and value to us (searched)

Status: DESIGN + measurement prototype (2026-12-26, branch `wip/duel-valuation`, off `wip/ctl-integrated` e01ddc579).
Nothing here changes play. The only code is a measurement driver (`scripts/owner_value.py`, test
`test/owner_value_test.py`) that writes a per-deck table no engine code reads.

## 0. USER rulings this answers (verbatim, 2026-12-26; recorded in `control-decks-checkpoint.md`)

Context: the Confusion in the Ranks exchange chooser (W3-CC, `wip/w3-cc` 323e575f5, `duel::SearchExchangeChoice`)
scores every legal exchange target with `DefenderLeaf`, which values permanents mostly as P/T bodies plus EE's
lock-piece weights (`DefenderPermanentValue`, WP14).

1. *"We should at some point get an idea of how much each thing is valued by your deck. This is also important for
   ordering targets so it is worth the effort from that perspective. The harder part is evaluating its worth to our
   current deck. We may need to allow for searching cases that are truly borderline in this way. i.e. Say creature A
   is bigger, but creature B has an ability that could help us we need to be a bit cautious to just pick A."*
2. *"Because swap value = Benefit from the opponent losing it + Benefit from us having it."*
3. *"The first is easier to quantify for each deck and we should do so at some point. The latter is trickier and
   where we might want to rely on search more heavily."*

Binding rules from CLAUDE.md that shape every proposal below: no greedy pick inside the search window (a table may
only ORDER or RESTRICT a provider's options); everything findable at unlimited budget (a budget may re-price work,
never make a line unfindable); a lossy prune is default OFF until an A/B, a large-budget check, and the USER's
agreement; a valuation term is a USER-owned default.

## 1. The proposal in one paragraph

**Owner value** `OV_D(X | s)`, "how much deck D loses when its permanent X leaves", is MEASURED per deck offline by
counterfactual removal: play D's games, exile one copy of X at the start of D's turn of round t, keep everything
else equal (same seed, so the same library), and record how much later D wins. The goldfish route (G1) needs no
engine change at all: it is the control-inject harness's `exile:<t>:<class>:<i>` clairvoyant sweep, which is
validated and in use, driven per deck by the new `scripts/owner_value.py`. It costs about 5.5 core-hours for
Merfolk, Stompy, Cyclone and Midrange Burn together at 200 games each. Control decks (Enchanted Evening), and the
DEFENSIVE value of a permanent (a blocker, a Wave), need the duel route (G2): DPE with an "ablate" hook, a small
measurement-only engine change specified in section 4.3. The table is stored as a deck artifact
(`<Deck>.ownvalue.json`), stamped like every generated artifact, and consumed first as an ORDER: the fallback for
decks that declare no threat tiers. **Value to us** `G_us(X | s)` is not tabulated. A cheap prior orders the
candidates, and a BORDERLINE rule defines which candidates must be searched early: near the top on the combined key,
or different in kind (an ability the top candidate lacks). The rule is a budget PRICE and an admission order, never
a gate, so at unlimited budget every candidate is searched. **Swap value** is `OV_opp(X) + G_us(X)`, in one unit:
turns of a race clock (section 6).

## 2. What exists (survey)

### 2.1 Valuation sources

| Source | Where | What it values | Status |
|---|---|---|---|
| `DefenderLeaf` | `src/duel/DuelChannel.cpp` (`DefenderLeaf`, `ChumpAwareTurns`) | Both boards as P/T bodies: a chump-aware race clock (turns for each side to kill), then `board` = sum of power + toughness, then life. Abilities are invisible except through P/T. | The leaf of the defender's block search, Wave windows, the annihilator/edict search, `SearchDevilKillChoice`, the FOV forecast's end score, and (W3-CC) `SearchExchangeChoice`. |
| `DefenderPermanentValue` (WP14, R2-47) | `DecisionProvider.h` hook; only `EnchantedEveningDuel` overrides | Extra board points for the defender's OWN permanents: Opalescence / Enchanted Evening 30, Enchantress's Presence 18, Sterling Grove 18, Parallax Wave 8 + 4 per fade counter. By name, so a stolen Opalescence counts for EE too. | Read only when a caller passes the defender's provider (blocks, Wave, annihilator, exchange chooser). Hand-authored. |
| `ThreatTier` (E1, adopted with E1A, default ON, USER Q4 2026-12-22) | Declared by the OWNER's duel class, read by the REMOVER through `OpponentProfile::threat_owner` (`DuelBase::OppThreatTier`, `ThreatKey`) | "Answer this first" tiers T0-T3 (+ always-first) with a within-tier score. EE: Grove shield, lock pieces, Wave value by counters and held cards. Merfolk: islandwalk lords, Hexcatcher with a spare Merfolk, the Island-maker, Vial by charge. | **This is hand-authored owner value.** Only EE and Merfolk declare. Stompy, Cyclone and Midrange Burn are untagged, so they fall to `RemovalValue`. |
| `RemovalValue` | `DuelBase.h` | Nonland > land, then mana value, then untapped. | The generic tie-break and the fallback for every undeclared deck. |
| Terastodon "Elephant verdict" | `DuelProviders.cpp` `TeraOpposingOrder`, `TeraMenuPrune` | Worth more or less than a 3/3 Elephant, plus lock-piece names. | Default-on prune (`MTG_DUEL_TERA_PRUNE`). |
| Land-hate NEED (`MTG_DUEL_LANDHATE_NEED`, default off) | `ColourNeedView` (`ColourNeed.h`) | A land's owner value as the colour demand its loss strands, from public information and the owner's declared need hooks. | **A structural owner value for lands.** It is the model for "derived" values in section 4.4. |
| `ctrlperm::Value` | `src/core/CtrlPerms.h` | The control-mode harness's value tier of the passive opponent's permanents, then mana value. | Goldfish control replay only. |
| `card_scores` | `MulliganProfile::card_scores`, `GameState::m_card_scores` | The opening-hand win-turn marginal of the k-th copy IN HAND (unadjusted group means; confounded with castability; see the GameState comment). | A keep/bottom feature. NOT a battlefield value, and not usable as one without measurement. |
| `OpponentProfile` | `src/ai/duel/OpponentProfile.h` | Matchup bits (sweepers, exile removal, small creatures, art/ench reliance, life pressure, interaction, discard), the printed decklist, lock-piece names. | Public matchup knowledge, the same information class a measured owner-value table belongs to. |

### 2.2 Search machinery the design reuses

* **Searched target axes.** In the duel the opposing target of an ETB removal (`OT<n>` post-pass, TurnSolver
  ~64000), Oblivion Ring (`OR<n>`), Parallax Wave, Sink into Stupor's bounce, the burn target axis (R2-40/51), the
  Ulamog cast-trigger multisets, and our own Confusion exchange (`exchange_pin`, the P27-X entry stream) are each
  one cast variant per legal target. The provider ORDER decides two things only: which variants a binding budget
  reaches first, and which of two equally scored lines wins. So an owner-value table plugged into those orders is a
  pure ordering of options that are already searched.
* **Playout picks beyond the horizon** (the permitted greedy): `EtbDestroyTargetPick`, `BestOpposingThreat`,
  `ExchangeTargetPick` (default: the front of the engine order, our biggest creature first), O-Ring's unpinned
  pick. Each takes the FRONT of the same order. Changing the order changes the playout policy, which is a quality
  lever (an A/B), not a search-space change.
* **Sound folds that already respect the USER's caution.** `RestrictExchangeCandidates` drops a candidate only
  when it is VANILLA and another vanilla candidate is at least as big on both power and toughness. A creature with
  an ability is never folded away by size. That is the USER's "creature B has an ability" case, already right.
* **Budget-scaled candidate caps (the PRICE shape).** `SearchAnnihilator` resolves every sacrifice candidate at
  unlimited budget and `SacCandidateCap(budget)` of them, in `DefenderSacClasses` order, at a finite one.
  `MTG_DUEL_SAC_VALUE_ORDER` (default off) orders noncreatures by `DefenderPermanentValue`. This is the template
  for section 5.3.
* **The FOV forecast scorer** (`FovScorer`, `FovScore`, DuelRunner `FovForecast`): a candidate is scored by playing
  the position forward with both sides' engines for `fov_turns`, with K determinisations and common random numbers.
  *"No card is weighted by hand."* This is the "rely on search more heavily" tool for decisions made by the side
  that is NOT searching (section 5.4).
* **Counterfactual harnesses.** The control-inject harness (`docs/design/control-inject-harness.md`): a batch job's
  `ctrl_inject` schedule exiles, destroys, discards or counters a goldfisher's object at a fixed round, with a no-op
  census (index 999) that logs each round's candidate list and is verified byte-identical, and
  `scripts/control_gauntlet.py`'s per-game clairvoyant index sweep. DPE (`docs/design/duel-dpe.md`,
  `src/duel/DuelDpe.*`): a duel game replayed to the start of a half-turn, the hidden information re-drawn M times
  with CRN, then two arms played on.

### 2.3 Consumers of an owner-value table (where it would be read)

| Consumer | Today's order | Value it needs | Shape of the change |
|---|---|---|---|
| Removal / exile / bounce targets (E1 sites: OT, OR, Wave, Sink, Ulamog, FoV sets, Shriekmaw / Slime / Skyclave / Breaker) | Owner's `ThreatTier` if declared, else `RemovalValue` | `OV_opp` (plus the threat to us; section 6) | ORDER of searched variants + the playout pick |
| Burn to a creature or walker (Midrange Burn, Searing Blaze, Incinerator, Lavamancer, Chandra) | Engine order over the searched axis | `OV_opp` against face damage | ORDER only (the face option stays) |
| Edict / annihilator sacrifice (our own) | `DefenderSacClasses` (tokens, lands, name order; value order behind a lever); `EdictOrder` hook unimplemented | `OV_us` reversed (least valuable first) | ORDER + the existing `SacCandidateCap` price |
| Steals (`steal_creature`, modal steal), exchange (Confusion) | Exchange: engine order, biggest creature first; non-active chooser: 1-ply `DefenderLeaf` | `OV_opp + G_us` | ORDER + BORDERLINE price (section 5) |
| Copy (Phantasmal Image, `CopyCreatureCandidates`) | Provider order, every target a branch | `G_us` only (the opponent loses nothing) | ORDER + borderline |
| Counters (Remand, Hexcatcher, Counterspell, Drown, Sink) | Response windows scored by the FOV forecast | `OV_opp` of the spell as the permanent it becomes; hand value for others | ORDER of window candidates; the forecast still decides |
| Discard from the opponent's hand (none in the small set; Thoughtseize class) | n/a | In-hand value (G1 measures it too: the `discard` kind) | ORDER |
| Pithing Needle / Stone Brain naming | Battlefield names first, then the decklist's activated cards appended | `OV_opp` of the named card's abilities | ORDER of the searched name menu |
| The opponent model (our forecast of what THEY remove) | The opponent's provider ordering OUR permanents by OUR declaration (E1 is owner-declared) | `OV_us` | The same table, read from the other side |
| `DefenderLeaf` board term | P/T + `DefenderPermanentValue` | `OV` as leaf points | A VALUATION term: USER-owned, default OFF (stage S4) |

## 3. The units problem, and the answer

Owner value and value to us must add up, so they need one unit. The candidate units are rounds of a goldfish kill
(G1), duel win probability (G2), and the race clock that `DefenderLeaf` already computes (`ChumpAwareTurns`: turns
for each side to kill the other). The proposal is **turns of a race clock**:
* G1 gives rounds of delay to the owner's kill: turns on the OWNER's clock, directly.
* `G_us` (section 5.2) is the change in OUR clock when X joins our board, which is what the leaf computes.
* G2 gives a win-probability delta. It converts to turns through a per-matchup slope (pp per turn of clock),
  fitted on the same G2 runs. For ORDERING alone no conversion is needed: within one consumer both terms can be
  compared after converting the measured one.
A consumer that only orders opposing targets (removal) needs no common unit at all: it ranks by `OV_opp`.

## 4. Half 1: owner value, measured per deck

### 4.1 Definition

For deck D, a permanent class X (a card name; copies are separate samples), round t, and a game state s at the start
of D's turn of round t: `OV_D(X | s) = E[kill round of D's game with one copy of X exiled at s] - E[kill round
without]`, with the same seed (so the same library and draws up to the removal). Unwon games count as 16 (the
control-mapping convention: `control_score.delay`, censored "bound", horizon 15); an unwon base game contributes 0.
Exile, not destroy: the measurement wants the bare loss of the permanent, without dies triggers (a deck whose
permanents WANT to die gets that column separately; section 4.7).

The table is averaged over the states the deck actually reaches, conditioned on what the measurement can see: the
round, how many copies were on the battlefield (the redundancy the threat-tier draft calls RED vs ADD), and the
partner pieces present (EE's "Opalescence is worth more with Enchanted Evening out"). Partner splits are kept only
where the data shows them (|diff| >= 2 se), never hand-chosen.

### 4.2 G1, the goldfish route (prototype on this branch)

`scripts/owner_value.py` (docstring has the commands). It is the control-inject harness, used on the deck itself:

1. **Stage 1 (`make`)**: one pooled batch, one `<key>__base` job per deck: 200 games on held-out seeds 8900001 + gi,
   at the deck's shipped play setting (the regression tier's depth-5 row, as `control_gauntlet.py`), `max_turns` 15,
   `ctrl_record` on, and the no-op census `exile:1-15:nonland:999;exile:1-15:land:999`. The census logs, at the start
   of every round of the deck's turn, the candidate list of each class. It changes nothing: the `--identity` twin
   (`<key>__plain`, no census) must match game for game. `arms` refuses to build on a failed identity check.
2. **Stage 2 (`arms`)**: per deck, class, round t in 2..5 and candidate index i, ONE job over exactly the games whose
   census at round t has a NEW name at index i (name-deduped: removing the second Llanowar Elves is the same
   experiment as the first) and whose base game had not already won before t. Seed and `game_index` pair each game
   with its base game (`skip_games` drops the rest). This is the harness's own "clairvoyant target" recipe
   (control-inject-harness.md section 7). The data dependency (stage 2 needs stage 1's census) is the only barrier.
3. **`report`**: per (name, round) the mean delay, se and n; per name pooled; copies 1 vs 2+; the top partner
   splits; split-half rank stability (Spearman of per-name means, even vs odd gi); drop counts (an arm whose
   injected name differs from the census is a diverged game and is dropped, never scored 0; so is a no-op).
   Output: `<dir>/ownvalue/<key>.ownvalue.json` (format `ownvalue-goldfish-v1`, stamped with HEAD:src, the decklist
   and artifact hashes, seeds, play setting) and `summary.txt`.

**Cost.** Per deck: base games + sum over games and rounds of the distinct names present. With 200 games, rounds 2-5,
both classes and an assumed three names per class and round (24 arm games per base game), `owner_value.py plan`
gives:

| Deck | ms/game (play setting) | Base | Arms | Total |
|---|---|---|---|---|
| Merfolk | 152 | 0.01 c-h | 0.20 c-h | 0.2 |
| Stompy Surprise | 174 | 0.01 | 0.23 | 0.2 |
| Unpredictable Cyclone | 3,209 | 0.18 | 4.28 | 4.5 |
| Midrange Burn | 422 | 0.02 | 0.56 | 0.6 |
| **Small set (G1-eligible)** | | | | **~5.5 core-hours** |

`plan <dir>` re-projects from the measured census once stage 1 has run (the assumed width is a guess; Stompy's elf
boards are wider, Midrange Burn's are narrower). Every suite deck at 200 games is roughly the gauntlet baseline's
cost times ~25: a few hundred core-hours. That is an overnight-class run, done once per frozen commit like a value
leaf, and only for decks that are being prepared for duel play.

**What G1 measures and what it misses.** It measures OFFENSIVE value: how much X speeds the owner's kill against no
interaction. That is most of the value of Stompy's mana elves and Archdruid, Merfolk's lords, Midrange Burn's
Swiftspear and Chandra, and Cyclone's (few) permanents. It misses DEFENSIVE value entirely (a blocker, a Wave, a
lock piece that stops the other side's creatures), and anything that only matters against an opponent (Vodalian
Hexcatcher's counter, Cosi's Trickster, Sink into Stupor's targets). EE is goldfish-disabled (a control deck), so G1
refuses it and points to G2.

### 4.3 G2, the duel route: DPE + ablation (specified, not built)

Needed for Enchanted Evening (all of its value is control) and for the defensive half of every other deck's value.

**Engine change (measurement only, inert without the job field; about 50 lines):**
* `duel::DpeCtl` gains `ablate_side` (0 = A, 1 = B, -1 = none) and `ablate_index` (the i-th distinct-name
  NONLAND permanent the side controls, in battlefield order; the same name dedupe as G1), or `ablate_name`.
* In `RunDuel`'s `dpe_step`, at `ht == c.half` (both side threads idle), and only when the ablated side is the
  NON-mover of that half-turn (so the removal reads as "the opponent's sorcery at the start of its turn", the same
  timing as G1): on the owner's thread, `ctrlinject::ApplyOwnerOp(owner.st, OwnerOp::Exile, {number})`. The mover's
  `Project(X.st, pv)` a few lines later rebuilds its view from the owner's `Snapshot`, so the channel needs no new
  message. Excluded (logged, the job stops at `h` with `dpe_ablated=0`): a permanent with an exile linked to it (an
  O-Ring or Wave holding the other side's card would need a Return message), a permanent the other side owns (a
  steal), an Aura's host (the Aura goes too; G2's first version keeps the class simple).
* `BatchRunner` parses `"dpe": {..., "ablate": {"side": "a"|"b", "index": i}}`; the `[dpe]` line gains
  `ablated=<name>|none`.
* Pairing: for one (deal, half h, re-draw m), the unablated arm is shared by every ablation class at that h.
  `value(X) = mean over m of [win(unablated) - win(ablated X)]` for the owner, with a 95% CI over pairs. DPE's
  re-draw already samples the hidden information the decider cannot know, here for the owner: the value is an
  average over hidden draws, never a clairvoyant one.
* Driver: an `ablate` subcommand in `scripts/duel_dpe.py` (snapshot halves sampled where the owner has two or more
  nonland permanents, rounds 3-6).

**Cost.** Per matchup and owner: deals x snapshot halves x (classes + 1) x M continuations, at about half a deal
each. Deal costs (both sides, K8, `duel-threat-tiers-draft.md` section 0): Stompy 414 core-s, Merfolk 773, Cyclone
1,749. **Pilot** (EE as owner vs Merfolk): 20 deals x 1 half x (3 classes + 1) x M=2 = 160 continuations x ~390
core-s = **~17 core-hours**. **Full** for EE vs four opponents at 40 deals x 2 halves x ~5 classes x M=2: about 3,800
continuations, 300-900 core-hours. That is too much to run blind, so the pilot decides whether the signal (a few
pp per class at se ~5 pp) is worth it, and the second step targets only the classes where G1 and the hand-authored
tiers disagree, or where G1 is blind (defensive pieces).

### 4.4 Derived priors (no games)

Used to choose what to measure, to fill names that rarely appear (a 1-of that is seldom on the battlefield at round
t), and as the cold-start order before a table exists:
* **The owner's own declaration** where it exists (EE and Merfolk `ThreatTier`): USER-approved per deck (Q-D,
  2026-12-19: *"Let's approve deck by deck."*). A measured table never silently overrides it (section 4.6).
* **The land-hate NEED** for lands (already a structural owner value).
* **Plan participation** from the stage-1 base games: how often X is among the sources that paid for, attacked
  in, or triggered on the deck's winning turn. Cheap to log, and a check on G1: a card that participates often but
  measures near zero is redundant (another copy or another source covers it), which is a real finding, not noise.
* **Cast order** (USER-owned per deck): an early-cast permanent is usually an enabler. A weak prior only.

### 4.5 The artifact

`decks/<Deck>/<Deck>.ownvalue.json` once adopted (until then it stays in the run dir). The rows hold per-name mean,
se, n, by round, copies, partner splits. The stamp holds HEAD:src, decklist and artifact hashes, play setting, seeds,
and the census spec, so staleness is checked like `control_gauntlet.py baseline check`. **Presence must never
activate play** (the sidecar trap in CLAUDE.md's value-leaf notes): every consumer reads it only behind its own
`EnvOn` lever. A rejected table ships as `<Deck>.ownvalue.DISABLED.json`.

### 4.6 Validation

1. **Precision**: se and n per row. A row with n < 8 is reported but never used to reorder (its name keeps the
   fallback key).
2. **Stability**: the split-half Spearman over names with n >= 8 in both halves must be >= 0.8 for the table to be
   used as an order. Below that, more games, not a different method.
3. **Agreement with the USER-approved tiers** (EE, Merfolk): every pair the two orders rank the other way round is
   LISTED for the USER with its numbers. The hand tiers stay in force until the USER rules per deck.
4. **Consumer A/B** (stage S2): DPE on the divergences of a paired duel A/B (EE vs an undeclared owner with the
   lever on/off), the per-deck net <= 0 bar, and every flip root-caused at d8 b0. Because the change is an ORDER of
   searched variants, the large-budget check is expected to show no completeness change, only finite-budget and
   playout-policy effects.
5. **Clairvoyance**: G1's per-game delays use the real library order, but the TABLE is an average over 200 games of
   draws, so it carries no per-game knowledge into play. A consumer reads the table, never the game it came from.

### 4.7 Limits (state them in any report built on the table)

* One removal at a time: no stacking (control-scoring-mode.md section 8.2 measured both increasing and diminishing
  returns for pairs). The copies and partner splits capture the first-order redundancy only.
* The goldfish deck re-plans after the removal (the harness drops its committed line), so the delay is a REAL
  player's loss, but against no opponent.
* Exile only. A permanent that wants to die (a dies trigger) or a token gets its value as a body leaving. A
  `destroy` column is one flag away if a consumer needs it.
* The table is per deck, not per matchup. A matchup-specific owner value is G2's job.

## 5. Half 2: value to us, searched

### 5.1 Where it matters

Only where we GAIN the permanent: steals (`steal_creature`, the modal steals), the exchange (Confusion in the
Ranks), copies (Phantasmal Image). In the small set only Merfolk's Image is live; the exchange and steals arrive with
the control decks (batch 5, W3-CC).

### 5.2 The cheap prior `G0_us(X | s)` (ORDER only)

* **Body**: the change in OUR race clock and blocking when X joins our side, which is `DefenderLeaf` (or the active
  side's equivalent) on the post-gain board minus the pre-gain board. It is computed on a copy, so it is exact for
  what the leaf sees.
* **Our deck's own valuation of X as one of ours**: `DefenderPermanentValue(X)` read from OUR provider (EE gives a
  stolen Opalescence its 30 points; that is already what the exchange chooser does).
* **Synergy tags** (cheap reads, never weights by hand beyond a tie order): a creature type our lords pump; an
  enchantment under our Opalescence or Enchantress's Presence; a mana producer of a colour our NEED lacks.
* **An ability flag** `ab(X)`: X has modelled non-body text (an activated ability, a static grant, a trigger,
  protection or evasion beyond what the leaf counts). This is not a value. It marks "different in kind" (5.3).

### 5.3 BORDERLINE: a price and an admission order, not a gate

For a decision with candidates c_1..c_n (exchange targets, steal targets, copy targets) and the combined key
`K(c) = OV_opp(c) + G0_us(c)` (section 6), sorted descending:

* **Borderline set** `B` = the top candidate, plus every candidate with `K(c) >= K(top) - delta`, plus every
  candidate DIFFERENT IN KIND from the top: `ab(c)` while not `ab(top)`, or `OV_opp(c) - body_opp(c) > margin` (most
  of its value to its owner is not its body). `delta` and `margin` are budget economics (section 8 Q3).
* **Admission**: B is admitted in the first wave, in K order. Every other candidate is admitted after it, in K order,
  each paying a PRICE in decision units that grows with its gap below the top (`ChargeDecisionUnits`, which returns
  immediately when `budget == nullptr`, the equip-route precedent in CLAUDE.md). At an unlimited root the price is
  never read: **every candidate is searched**. At a finite budget the cheap, close and different-in-kind ones are
  searched first, which is exactly the USER's *"we need to be a bit cautious to just pick A"*.
* **No collapse**: no candidate is removed by B. The vanilla-dominance fold (`RestrictExchangeCandidates`) stays the
  only removal and stays sound (it never touches a candidate with an ability). "Do nothing more" is untouched: these
  are sub-decisions of an action, not the phase's option set.

This is the "budget-staged admission order" CLAUDE.md sanctions for getting a lossy lever's benefit legitimately, and
the `SacCandidateCap` shape already in the duel.

### 5.4 The decisions the OTHER side makes for itself

`SearchExchangeChoice` (the non-active chooser) does not search at all beyond one ply: every candidate is exchanged on
a copy and scored by `DefenderLeaf`. That is where the bigger body wins today. Proposal, two stages:
1. Score every candidate with the leaf plus `OV_opp` (the active side's measured owner value, read from ITS
   declaration: the same public matchup knowledge E1 uses).
2. Re-score the borderline set B with the FOV forecast scorer (the response windows' scorer: both engines forward,
   K determinisations, CRN), in K order, under the chooser's budget. At an unlimited budget every candidate is
   forecast. The forecast decides; the leaf only orders.
The driver already builds a forecast for the response windows (`Y.resp.y_st` / `y_ai`), so the exchange chooser can
take the same scorer through `duelhook::t_exchange_choice` without a new channel.

### 5.5 The searching side's own exchanges, steals and copies

Already searched per outcome (the exchange fan clones the plan once per distinct outcome). What the design adds is
the ORDER of the fan (K), plus the borderline price for the non-borderline outcomes. Beyond the horizon,
`ExchangeTargetPick` takes the front of K instead of "biggest creature first". That is a playout-policy change (a
quality lever), A/B-ed.

## 6. Swap value = owner loss + our gain

| Decision | Key (in race turns) | Notes |
|---|---|---|
| Exchange: give our entrant E, take X | `OV_opp(X) + G_us(X)` | E's loss to us and gain to them are the same for every candidate, so they drop out of the ORDER (they matter only for whether the line is good at all, which the search decides). |
| Permanent steal (Control Magic class) | `OV_opp(X) + G_us(X)` | |
| Temporary steal (Threaten class) | `OV_opp(X)` for this turn's race + `G_us(X)` as an attacker this turn | The "turn" columns of the G1 table (round t only) fit this. |
| Removal (destroy / exile / bounce) | `OV_opp(X)` (+ the threat to us) | G1's offensive value IS the threat to us in a race: how much sooner the owner kills. A temporary answer (bounce) reads the tier's `temporary` context, as E1A does. |
| Copy (Image) | `G_us(X)` | The opponent loses nothing. |
| Our own sacrifice / edict | `-OV_us(X)` (least valuable first) | The same table, read for our own deck. |
| Counter a spell S | `OV_opp(S as a permanent)`; a non-permanent spell needs the `counter` kind of G1 | The harness's `counter:<t>:<i>` sweep measures it with no new code. |
| Discard from their hand | the `discard` kind's in-hand value | Same harness. |

The combination is an ORDER everywhere. Wherever the order decides a choice outright (the playout pick, the
non-active chooser at stage 1), section 5's borderline search is what keeps "bigger body vs useful ability" from
being decided by the key alone.

## 7. Staging plan

| Stage | What | Gate | Default |
|---|---|---|---|
| **S0** (this branch) | Design + `scripts/owner_value.py` + its unit test + a plumbing smoke | none: measurement tooling only, nothing reads it | n/a |
| **S1** | G1 tables for Merfolk, Stompy, Cyclone, Midrange Burn (one pooled batch per stage, ~5.5 core-hours); validation report; the disagreement list against Merfolk's declared tiers | split-half >= 0.8 | n/a (no consumer yet) |
| **S1b** | G2 engine piece (DPE ablation, section 4.3) + EE pilot vs Merfolk (~17 core-hours) | the pilot shows per-class signal above its CI | n/a |
| **S2** | Consumer 1: the E1 fallback. `DuelBase::ThreatKey` reads `OV_opp` when the owner declares no tier (Stompy, Cyclone, Midrange Burn), above `RemovalValue`. Lever `MTG_DUEL_OWNER_VALUE_ORDER` | A/B on the decks that move (EE and Merfolk removing permanents of the undeclared decks), d8 b0 recovery, net <= 0 per deck | **OFF** until the A/B; adoption is the USER's (it changes the playout pick as well as the order) |
| **S3** | Borderline machinery: the price for the searching side's exchange / steal / copy fans; the two-stage non-active exchange chooser (after W3-CC lands) | A/B + d8 b0 on the control decks that hold Confusion / steals | price: OFF until A/B (it re-prices only, so it is inert at unlimited budget); two-stage chooser: a play change (more search), validated as one |
| **S4** | Owner value as a LEAF term (a generic `DefenderPermanentValue` from the table, converted to board points) | A/B; it changes the leaf at every budget | **OFF**, USER-owned valuation lever (like `MTG_DUEL_PW_LEAF`) |
| **S5** | Measured owner value replacing a hand-authored tier list (EE, Merfolk) | per deck, the USER's ruling (Q-D) | the hand tiers stay |

Nothing in S2-S4 is a pure ordering of already-searched options ONLY, because the same order feeds the playout pick
beyond the horizon. So all of them start default OFF behind `EnvOn`.

## 8. Questions for the USER (each with the default in force meanwhile)

* **Q1. Measured vs hand-authored owner value where both exist (EE, Merfolk).** When G1/G2 disagree with the tier
  list you approved, which wins? *Default: your tier list stays; every disagreement comes to you with its numbers,
  deck by deck (your Q-D ruling).*
* **Q2. G2 (duel) budget.** The EE pilot is ~17 core-hours and a full EE table is 300-900 core-hours. Is a full duel
  table for EE worth that, or should EE's owner value stay hand-authored (the E1/E1A tiers you already approved) with
  G2 used only as a spot check? *Default: run the pilot only, and bring the result back before anything bigger.*
* **Q3. The borderline width.** `delta` (how close counts as close) and `margin` (how much non-body value makes a
  candidate "different in kind"). They are budget economics, not completeness (everything is searched at unlimited
  budget), but they decide what a normal budget sees. *Default: delta = 1 race turn, margin = 1 race turn, and
  every ability-bearing candidate counts as different in kind from a vanilla top candidate. Measured in S3.*

## 9. Measurement manifests for the parent (not run here)

* **S1 (G1, the small set's goldfish decks).** Stage 1:
  `python3 scripts/owner_value.py make build/scratch/duel/ownvalue-s1 --decks merfolk,stompy,cyclone,midrangeburn
  --games 200 --identity merfolk`, then ONE batch over `build/scratch/duel/ownvalue-s1/manifest.json`. Stage 2:
  `python3 scripts/owner_value.py arms build/scratch/duel/ownvalue-s1`, then ONE batch over `.../arms/manifest.json`
  with `--game-log-dir .../arms`. Then `report`; copy `ownvalue/` to `logs/duel/ownvalue-s1/`. Stage 1 is ~0.2
  core-hours (it fits the small lane at 2 slots); stage 2 is ~5 core-hours (a big-lane run at full `nproc`, or the
  lane overnight).
* **S1b** needs the section 4.3 engine piece first.

## 10. Checkpoint

* Branch `wip/duel-valuation` (worktree `.claude/worktrees/duel-valuation`), base e01ddc579.
* Done: this doc; `scripts/owner_value.py`; `test/owner_value_test.py` (synthetic, `python3 test/owner_value_test.py`);
  plumbing smoke (section 11).
* Next: S1 (the parent runs the manifests above), then S1b's engine piece.

## 11. Plumbing smoke (2026-12-26)

PENDING at handoff. A lane-sized plumbing check (2 slots, cap 4 GB per slot): Merfolk, 6 games, rounds 2-3,
`--identity merfolk`, run with the primary checkout's `build/Release/mtg`. Script:
`build/scratch/duel/ownvalue-smoke/run.sh` (stage 1 batch, `arms`, stage 2 batch, `report --min-n 2`). Lane job
PID 1410933. Markers: `build/scratch/duel/ownvalue-smoke/run/DONE` (success) and an `exit N` line appended to
`build/scratch/duel/ownvalue-smoke/lane.log`. What it checks: the census identity twin (6/6 byte-identical), and that
the arms' injected names match the census (`dropped` mismatch / noop near 0). Six games carry no statistical meaning.
