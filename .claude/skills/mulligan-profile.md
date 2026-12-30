# Mulligan Profile Generation Skill

Authoritative guide for generating **exhaustive bucketed mulligan profiles** (the keep + bottom
policy) and pooling that (expensive) work across machines. This is a **separate, late stage** from
`analyze-deck` (which implements cards, checks coverage, and validates play) — read it whenever the
user asks to **generate / regenerate / pool / A-B / adopt a mulligan (keep or bottom) profile**, or to
**hand profile generation to the secondary machine**.

Full design + validation history: [docs/design/exhaustive-keep-policy.md](../../docs/design/exhaustive-keep-policy.md).


## THE ENGINE IS PGO+LTO. GENERATION RUNS ON `build/PGO` (user, 2026-10-08)

USER: *"we should be using PGO+LTO for everything except maybe quick development cycles."* A keep
generation is the single longest run in this repo — **measured 1.32x on exactly this workload**
(`MTG_KEEP_BENCH`, 1000 size-7 floor rollouts at d2/b3, interleaved A/B, thread-CPU time: Release
129-135 ms/rollout, PGO 103-111, PGO+LTO 99-100). On a 10 h generation that is **~2.5 h back for a
one-off ~10-15 min build**, so it is never the wrong trade here.

**`mullgen.sh run` and `validate` already do it for you** — they call `harness_pgo_ensure` first
(`scripts/mullgen.sh`), which builds `build/PGO` if it is not fresh, and `harness_bin` /
`harness_analyze_bin` then return it. The legacy opt-in `MTG_GEN_PGO=1` **is now the default**;
`MTG_GEN_PGO=0` is read as `MTG_PGO=0`. So the whole-command route needs nothing from you except:

* **COMMIT `src/` FIRST.** `build/PGO` is trusted only while its `SRC_TREE` stamp equals `HEAD:src`
  *and* `src/` is clean. A dirty `src/` silently falls back to `build/Release` — you lose ~25% of a
  multi-hour run's throughput and **nothing warns you**. This also lines up with Rule 0 below: you
  are supposed to be on a frozen commit anyway, so there is no tension.
* **`MTG_PGO=0` pins Release**, and belongs on **both** arms of any wall-clock comparison.

**EVERY HAND-TYPED `./build/Release/mtg-analyze ...` BELOW IS THE SLOW PATH.** The raw invocations
in this skill (the feasibility pre-check, the digest battery, the regret print, the A/B harnesses)
predate PGO and name `build/Release` literally. When `build/PGO` is fresh, prefer:

```
BIN=$(bash -c 'source test/lib/harness.sh; harness_analyze_bin')   # -> build/PGO or build/Release
$BIN decks/<name>/<name>.cod --cards-json src/cards/data/cards.json ...
```

A probe that takes a minute does not care. **A multi-hour one does, and a frozen `mtg-analyze` copy
cares most of all** — if you `cp` a binary aside for a long run (see Rule 0), copy the **PGO** one.

**WHY IT CANNOT CHANGE THE ARTIFACT:** PGO/LTO alter code layout, inlining and branch prediction
only — **no `-ffast-math`, no `-march`** — so the computation is identical, measured byte-identical
on both the rollout digest and the play digest. **A journal rolled under Release therefore RESUMES
under PGO**: the resume gate keys on `bucket_fp / deck_fp / seed_base / K / max_mull / equiv_seed /
R / PlayIdentityAllows`, and the play digest is unchanged by the compiler, so switching to PGO
mid-generation does **not** invalidate a journal. (Which is the opposite of the recipe/R mismatch
that destroyed one — see the journal rule in CLAUDE.md.)

## HARD PRECONDITION — the deck MUST be in the regression suite (user directive, 2026-09-26)

`scripts/mullgen.sh run` **refuses to start** (exit 3) unless the deck resolves to a key in
`test/regression_cases.sh`. The check runs before the report is truncated and before any rollout, so the
error is early and destroys nothing.

```
python3 scripts/suite_gate.py --require decks/<Deck>    # what the driver calls
python3 scripts/suite_gate.py --cost    decks/<Deck>    # the 0.65x rule at each deck's shipped play setting (wall gate; --contended: units + time sanity; analyze-deck.md)
```

**Why this driver specifically needed it:** `run_regression` silently logs `not in
test/regression_cases.sh -- skipping (nothing to move)` and returns 0 for a non-suite deck, so the
adoption reports **VALIDATION PASSED** having run one fewer check than every other deck gets. The two
A/Bs are still hard gates, but the suite report — the thing that would catch collateral damage to other
decks — just vanishes. WhiteKnights shipped that way on 2026-09-26 before this gate existed.

A deck may only be ADDED to the suite if its per-game cost **ignoring its own mulligan-bottom trials** is ≤ **0.65x** Hinata's, each deck at its **shipped play setting** (USER 2026-12-24: *"I am changing the bar to 0.65 ... Just under 2/3 of Hinata seems okay to me."*; 2026-12-26: *"comparing play settings of the deck to play settings on Hinata is the primary thing"*) — **PINNED to Hinata** (USER 2026-10-22: *"We shouldn't be arbitrarily increasing the limit"*), Hinata measured in the same pooled run. Exceptions are rare and the USER's alone (*"I'm the only one who decides when an exception is required."*). Full rule and the measurement: `CLAUDE.md`, "THE COST RULE". `scripts/suite_gate.py --cost decks/<Deck>` applies it (`--probe <stdout> <manifest>` for a deck not yet in the suite). If it is over: report it to the user and make getting it into
range the first goal — **do not** generate anyway and do not exempt the deck.
`MTG_ALLOW_UNTESTED_DECK=1` overrides and is a USER decision, never an agent's.

## SERIAL, IN ORDER -- AND NOW BEFORE THE VALUE LEAF (user directive 2026-08-31; order changed 2026-10-18)

**profile -> mulligan -> value leaf** (USER 2026-10-18, *"at least for the time being"*: *"We were able to
make some optimizations to the no-leaf approach and these mean that the value-leaf is currently
underperforming. Hence, the mulligan profile is the obvious thing to run first as it has significant
performance implications."*). A mulligan generation *or* its `recommend` scout still runs ALONE on the box,
after the profile stage has finished, at the deck's real `mull_gen` settings -- which `mullgen.sh run` now
screens itself before the first table. CLAUDE.md is authoritative. What still holds:

1. **Bottoming dominates a deck with no keep table.** Every mulligan's bottom is chosen by playing out each
   candidate as a full game at play settings (Galadriel: ~96% of CPU at d3 b10). The keep table removes
   that, and it fixes the hand mix the value leaf is later fitted on -- the reason this stage goes first.
2. **Never hand-write a `<deck>.value.json`.** Sidecar presence activates the hybrid in play; the
   generation setting goes into `<deck>.profile.json` until a sidecar exists, and `mullgen.sh run` carries
   it over when one appears.
3. **Contention corrupts a timing deliverable.** A `recommend` projection IS a wall-clock number;
   measured on a shared box it cannot answer the question it was run for.
4. **A later value leaf does not by itself mean regenerating the table** (Rule 0 below: generation binds,
   a profile's lifetime does not). A regen after adopting a leaf is the USER's call.

The old reason for the reverse order -- the leaf changed generation cost by 1.35-84.8x, so a gen without it
timed the slow path -- no longer holds with the no-leaf optimizations. If a leaf overtakes the no-leaf
shapes again, raise the order with the USER; do not switch back unilaterally.

2026-08-31 (Mirrorwing): a probe was run alongside a live value-leaf generation, before it
finished, at inherited depth 5 instead of the deck's d3/b3 -- wrong on all three counts at once. It
read 8 rollouts/s and the "too expensive for one night" conclusion drawn from it was retracted.

## NEVER BLOCK THIS RUN ON A QUESTION (user directive, 2026-08-31)

Generation is the long pole — tens of hours. **Nothing may hold it up pending a user reply.**
Surface any question in your message so the user sees it if they are reading, then start/continue
the run in the same turn. Do not call `AskUserQuestion` and do not end a turn waiting.

Apply the one-line test before letting anything wait: *does this answer change what the run
computes?* Generation depends on **play correctness** (mismatch harnesses, play-invariants,
claude-play sweep) and on the frozen commit. It does **not** read the viewer decision manifest,
card-param classifications, naming, or docs — so a question about any of those cannot block it.

This is written from the failure: on 2026-08-31 a ~36 h Mirrorwing value-leaf run was left
unstarted on a just-freed 32-core box while the agent blocked on whether three `cards.json` params
were inert — viewer paperwork with no bearing on the run at all. The window was the user's weekend
and it did not come back. Only two things genuinely stop you: a destructive/irreversible action, or
a fork where either choice would waste the run (which deck, which list, which commit to freeze).

## What this produces

For a compressible deck (equivalent cards merge into few buckets), the mulligan decision is a pure
function of the hand's **bucket composition**, so every distinct hand is *evaluated* rather than a
model *fit*:
- `<deck>.keepmodel.exhaustive.profile.json` — the runtime policy (keep flags + bottoming targets).
- `<deck>.keepmodel.exhaustive.raw.json` — the poolable raw sidecar (per-comp rollout `sum`+`count` +
  fingerprints), the unit of cross-machine merging.

At runtime `AIEngine::KeepHand` consults the policy first (presence-gated: a hand it can't resolve
falls through, so decks without a profile are byte-identical). **Keep is default-on whenever the
profile is present, and every generated profile now bakes bottoming ON** — there is no
generation-time off switch (see "Bottoming" below). The `bottoming_enabled` flag still exists in the
format (legacy profiles / runtime), but generation always sets it true.

## Rule 0 — generate LATE, on a FROZEN commit

Exhaustive generation is **expensive *and* commit-bound**: the raw sidecar stamps a `commit`
fingerprint, and the merge tool refuses to pool sidecars from different play-logic. So a later card/rule
fix changes the commit and **invalidates every prior sidecar** for that deck. Therefore:

> **Only generate an exhaustive profile once the deck's cards are implemented, reviewed, and play is
> validated (claude-play sweep / regression clean), and you don't expect further commits that change
> rollout results.** Never spend the rollout hours while play may still have bugs.

Corollary: on the exhaustive route we **skip `analyze-deck`'s static-profile grid entirely** (it is its
own expensive optimisation; don't pay for a baseline you're about to replace).

### Rule 0 binds GENERATION, not a profile's lifetime — do NOT regenerate for every later commit

Distinguish two things agents keep conflating (and getting stuck on the wrong one):

- **Mid-generation invalidation (real).** A play-logic change *during* a gen — or across machines you
  pool — is genuine invalidation: cells rolled before vs after the change use different play, so the table
  ends up **skewed / unbalanced across entries** (some entries evaluated on old play, some on new). That
  is the whole reason to freeze on ONE commit, and why the merge refuses to pool sidecars from different
  commits.
- **After-generation "invalidation" (a non-problem).** A finished, validated profile does **not** expire
  when a *later, unrelated* commit moves its `play_digest`. The whole table was generated under one
  consistent play logic, so it is internally balanced; a moved digest only means "these rollouts would
  differ slightly if re-rolled today", not "this profile is now wrong". **You cannot — and must not —
  regenerate every deck's profile for every engine commit.**

The `play_digest`/`commit` fingerprints gate **pooling and resume** (the mid-gen concerns), NOT runtime
*use*: at play time the profile is presence-gated and applied regardless of digest. So:

> A profile stays adopted until it demonstrably **underperforms on the current engine**. The bar for
> keeping/adopting is **net benefit under the CONFOUNDED bottoming A/B + no major regression in the
> rebaseline on today's engine** — NOT a matching `play_digest`. Regenerate only when a change plausibly
> and materially moves *this deck's* play (or the deck's list changes), confirmed by a **regression**,
> not by a digest diff.

#### Settling the mid-gen case in ~2 minutes: probe the digest, don't argue about the commit

The first bullet above (mid-generation invalidation) is real but is a **measurement, not a reading of
the commit log** — and on a shared branch the commit log will look alarming. During one 36.7 h
KittyEquipment run, 50 commits landed including a leaf tie-break adopted default-ON whose own message
named this deck among its regressed games, and a mana tap-order fix aimed exactly at its Sol Ring +
Plains pairing. Both looked disqualifying. Neither moved the deck at its **generation** settings.

```bash
git worktree add /tmp/wt_head origin/<branch> --detach && (cd /tmp/wt_head && bash build.sh)
mkdir -p /tmp/dg && cp -r decks/<name> /tmp/dg/           # ISOLATED copy -- see the warning below
rm -f /tmp/dg/<name>/*journal* /tmp/dg/<name>/*raw.json* /tmp/dg/<name>/*gencache*
cd /tmp/dg && /tmp/wt_head/build/Release/mtg-analyze <name>/<name>.cod \
    --cards-json <repo>/src/cards/data/cards.json --gen-mulligan recommend
#  -> "rollout-config play digest (dN/bM, 64-game battery): <hash>"   then KILL it
```

Compare that hash to the one the running gen printed at startup. Same hash ⇒ the incoming commits do
not change this deck's play at gen settings, the labels are current, and nothing needs restarting.

- **Copy the deck to an isolated directory.** `--gen-mulligan` writes its journal/raw/gencache next to
  the decklist; pointed at the live folder it will fight the running generation for its own artifacts.
- **Kill the probe by pid from `ps`, not `$!`** — see the wrapper-pid trap; a probe believed dead once
  held ~6 cores against the user's generation.

**The related hazard — FIXED 2026-08-28 (`6fa7dba0`), but keep freezing the binary anyway.** The
journal's resume gate used to check `bucket_fp`/`deck_fp`/`seed_base`/`K`/`max_mull`/`equiv_seed`/cap
`R` and the rollout depth+budget but **neither `commit` nor `play_digest`** — so a rebuilt binary
carrying engine changes would resume an in-flight journal silently and mix rollouts from two engines,
precisely the skew Rule 0 exists to prevent. Both resume paths now gate on play identity
(`PlayIdentityAllows`, preferring `play_digest` and falling back to `commit`), so that resume is
REFUSED loudly instead. Still `cp build/Release/mtg-analyze <logdir>/mtg-analyze.frozen` before a long
run and resume with that copy: a refusal costs you the run's remaining resumability, and the frozen
copy means the question never arises. (`RunKeepMerge` always did this correctly, which is where the
prefer-digest rule came from.)

## The three mulligan tiers over a deck's life

| tier | policy | cost | when |
|---|---|---|---|
| **1. Defaults** (`MulliganProfile::DefaultProfile`) | generic, deck-agnostic | free | earliest card/rules bug-shaking — mulligan quality doesn't affect rules-correctness. May be bad for an atypical deck. |
| **2. Low-R exhaustive** | deck-aware keep **+ bottoming** (both on) | minutes | once you want the deck playing *sensibly* while polishing. Doubles as a pipeline smoke. |
| **3. High-R exhaustive** | more-precise keep + bottoming | hours–days (secondary machine) | after play is frozen — the definitive, adopt-able profile. |

Note **static is skipped** — the deck runs on defaults, then a low-R exhaustive, then the high-R
profile. Both keep AND bottoming are ON at every tier (there is no bottoming-off generation option). Keep
is robust at low R (it beats the *trained* static baseline by ~0.03t in-game at R=20). Bottoming's argmin
over sub-comps is more R-sensitive, so higher R sharpens it — but blind bottoming is the correct
blind-to-shuffle policy at *any* R (confound correction below), so you never ship it off; you just gain
precision with R. Confirm each profile with the confounded A/B.

## Feasibility pre-check (do this first)

Distinct-hand count ≈ `C(K+6,7)` where K is the effective bucket count. **1-ofs are the killers** (each
is a fresh dimension); 4-ofs self-collapse. Cheap check without a full run:

```bash
# ~1 min: prints the merged buckets so you can read K.
MTG_EQUIV_DISCOVER=1 MTG_EQUIV_PROBES=400 MTG_EQUIV_THRESHOLD=0.01 \
  ./build/Release/mtg-analyze decks/<name>/<name>.txt --cards-json src/cards/data/cards.json --max-turns 8
```

**Fetchlands ALWAYS merge, as a class, regardless of what the threshold says** (user, 2026-08-14).
This is now BY CONSTRUCTION in `DiscoverEquivalence` — no flag, nothing to remember — alongside the
goldfish-inert merge. It exists because on FiveColour the documented `0.01` threshold merged NOTHING
(K=31, every card its own dimension): the five fetchlands measure 0.0125–0.035 apart, just above it.
Merging that one cycle is worth **2.86x** (5,655,953 size-7 hands → 1,977,898, measured). Leaving a
known equivalence to a distance threshold makes a 2.9x cost difference a deck-by-deck coin flip. The
rule stops at fetchlands: duals measure ~5x further (0.07+) and that is real signal on any deck whose
mana creatures scale with colours. See `docs/design/fivecolour-mulligan-and-slow-atom.md`.

**A discovery cache from before a discovery change is stale.** The cache's fingerprint covers
discovery's INPUTS; `kDiscoveryVersion` (in `ExhaustiveKeep.cpp`) covers what discovery DOES with
them. Bump it whenever the clustering can move for unchanged inputs, or every deck with an existing
cache silently keeps its old buckets.

Then `hands ≈ C(K+6,7)`, and runtime ≈ `hands × 2(pd) × R / (~110 rollouts/s/core × cores)`. Rough
guide: K=10 → 7.8k hands (Slivers), K=15 → 114k, K=24 → ~1M, K=60 (all 1-ofs) → infeasible. If K is
too large: lower R (keep tolerates it), or fall back to static/defaults for that deck.

## NEVER generate a table for a union/superset deck

Standing user directive (2026-08-18, restated absolutely 2026-08-19: *"I never want a union deck!"*,
*"Absolutely never."*). The banned object is a DECKLIST nobody would play. A union TABLE covering
the plausible 60-card combinations you are actually testing is fine and is the right way to share
an apparatus — *"A union table based on a number of different plausible combinations that we want
to test is different"* (user). Test: **is every cell reachable by an arm you will actually run?**
Scope coverage to the arms of the CURRENT test, never widen it to serve hypothetical later tests.
Pool per-arm tables with `scripts/keepstore.py` where they already exist. A superset raises K (cells go as `C(K+6,7)`) and most of its cells are
unreachable by any arm — measured at 31.7% — so the hours buy apparatus nothing can query. One
violation cost 5+ hours on a 74-card / K=20 / 1,167,340-cell table. If a comparison seems to need
one, ASK. Full rationale: `.claude/skills/deck-screening.md` Rule 0a.

## Generating a profile

### The normal path — ONE COMMAND (`scripts/mullgen.sh run`)

```bash
bash scripts/mullgen.sh run decks/<Deck> fast   # generate, THEN validate + gate (fast is the default; complete only when asked)
bash scripts/mullgen.sh status decks/<Deck>                # where is it up to
```

**Use this, not the bare binary.** Generation and validation are one operation because separating
them does not work: this skill has always prescribed the A/B below, and on 2026-08-28 a 3.9 h
StompySurprise generation still landed a profile that was **LIVE** — keep is presence-gated, so the
file existing IS adoption — with zero games ever played against it. An instruction an agent has to
remember is not a gate. The driver runs, per case:

* **first version** — keep (exhaustive vs static) **and** confounded bottoming, both hard gates;
* **regeneration** — one significant A/B, old table vs new, both arms in the shipping condition;
* then the **regression suite**, reported and *never* a rejection (see the GT note under Bottoming).

The bar is **"at all worse on average"** — no significance margin. A check that lands too close to
call escalates: another round of fresh, disjoint seeds, pooled. On failure the profile is
**quarantined** to `<stem>.keepmodel.exhaustive.profile.DISABLED.json` (renaming is what actually
deactivates a presence-gated artifact), and a failed regen additionally restores the incumbent. A
sample below 12 seeds × 500 games is REFUSED rather than ruled on — an under-powered reject is not a
conservative failure, it is a wrong one (a 2-seed probe once quarantined a good profile on noise of
the opposite sign to the real answer).

### The underlying flag (`--gen-mulligan`) — what the driver calls

Reach for this directly only when you are deliberately generating *without* validating (a scout, a
chunk for cross-machine pooling). Don't hand-set the `MTG_KEEP_*`/`MTG_EQUIV_*` knobs — the recipe
takes **no parameters but the recipe**, pulls the rollout depth/budget from the deck's **play
profile** (`value_play`), and prints its effective settings so a run is self-documenting.

```bash
# 1) SCOUT first (cheap, bounded): one rollout of every cell -> a wall-clock estimate + the slowest cells.
./build/Release/mtg-analyze decks/<name>/<name>.cod --cards-json src/cards/data/cards.json \
    --gen-mulligan recommend
#    -> GEN-TIME PROJECTION: complete ~Xh / fast ~Yh vs the ~8h overnight window (MTG_KEEP_OVERNIGHT_H),
#       and the top-12 slowest rollouts (watch for a degenerate combo cell BEFORE committing hours).

# 2) Then generate with the recipe you chose from the estimate:
./build/Release/mtg-analyze decks/<name>/<name>.cod --cards-json src/cards/data/cards.json \
    --gen-mulligan fast          # adaptive bottoming, R30 -- THE DEFAULT (USER 2026-10-19, below)
#   --gen-mulligan complete      # full bottoming, R40 -- only when asked, or clearly cheap for this deck
```

- **complete** = full bottoming + cap R40; **fast** = adaptive bottoming + cap R30; keep is always
  adaptive (floor 2). See the recipe study (quality cost ≤ ~0.02t; fast saves ~22–38% of gen).
- **DEFAULT TO `fast` (USER 2026-10-19):** *"You should default to fast if no other instructions are given
  unless we have clear reason to believe it will be fast."* Use `complete` only when the USER asks for it or a
  projection shows it is clearly cheap for this deck -- and say which, and why, when you launch. The recipe is
  pinned by the journal's R at launch, so the choice is only cheap to fix in the first minutes: Landfall
  2026-10-19 was launched `complete` by inertia (K=18, d3/b3, ~150 ms per game) and was 14 h in before anyone
  noticed, when restarting at `fast` no longer paid. Always pass the recipe explicitly to `mullgen.sh run`.
- **Depth/budget** come from `value_play.mull_gen_depth` / `mull_gen_budget_ms` (in `<deck>.value.json`
  when a sidecar exists, else `<deck>.profile.json`); unset → inherit the play depth → built-in default.
- **THE SETTING SCREEN IS A STAGE OF `mullgen.sh run` (USER 2026-10-18):** *"I'm not so fond of using play
  settings ... We should have run the setting test first ... make it a mulligan profile stage that only
  runs when it hasn't been done yet."* Before the first generation (no journal), if the contract lacks
  that pair, `mullgen_finalize.py --write` measures it (`derive_mullgen_setting.py`: candidate settings
  scored for rank fidelity vs play, cheapest clearing rho 0.99) and records K. The pick is ALWAYS written,
  even when it equals play settings -- the pair's presence is the "screened" marker. Never hand-write it
  to skip the screen. Galadriel 2026-10-18 is the case that prompted it: its first table generated at
  play settings (d5 b20) because the screen lived in a value-leaf phase that had not run.

### Three properties every run has, that nothing can switch off

`docs/design/keepgen-no-off-switches.md`. There is **one execution path** and it is always:

- **Continuous / batched.** A single pooled queue covers discovery, the play-digest battery, the
  sub-tables and the size-7 floor+refine. No phase joins before another starts, so cores go idle only on
  the final live cell. There is no schedule to select (the old `MTG_KEEP_R_FLOOR` didn't tune the
  schedule, it *selected* a uniform one — and was the env route's **default**). The floor is derived;
  **a cap R below 2 is rejected**, not silently downgraded.
- **Slow-game reporting.** Every rollout in every phase is timed. Anything ≥ 30 s streams live to stderr
  *and* to `<raw>.slow.log` with the seed that reproduces it; the top-12 print at each heartbeat, at
  floor-complete and at end-of-run. `MTG_KEEP_SLOW_MS` may only **lower** the stream threshold — `=0` no
  longer disables it (that is how the Creature Giving scout ended up with no slow list at all).
- **Incremental.** Every completed cell is journalled as it commits, so **re-running the identical
  command resumes** — there is no resume flag and no driver script. Buckets are cached next to the deck
  (`<stem>.keepmodel.gencache.json`), a `recommend` probe is reused as the real gen's r=0 slice
  automatically, and an interrupted run's `.journal` can be pooled directly (below), so nothing is repaid
  and nothing is stranded.

### Manual / advanced path (pin every param — for multi-machine pooling)

Same engine, same single path — this route exists only to pin the *bucketing* and the seed across
machines. **Pin every discovery parameter**: the buckets (and thus the poolable `bucket_fp`) depend on
all of them, so they must match across any machines you intend to pool. There is no floor/schedule knob;
`MTG_KEEP_ROLLOUTS` is the cap R and must be ≥ 2.

```bash
MTG_KEEP_EXHAUSTIVE=1 \
  MTG_EQUIV_PROBES=400 MTG_EQUIV_THRESHOLD=0.01 MTG_EQUIV_DEPTH=5 \  # bucketing (pinned)
  MTG_EQUIV_SEED=20260701 \                                          # FIXED bucket seed (all machines)
  MTG_KEEP_ROLLOUTS=<R> \                                            # cap R (>=2); floor is derived
  ./build/Release/mtg-analyze decks/<name>/<name>.txt --cards-json src/cards/data/cards.json \
    --max-turns 8 --seed <SEED_BASE>                                 # SEED_BASE = the rollout run id
```

(`MTG_COMMIT` is optional: the recipe path auto-stamps the sidecar from `git rev-parse --short HEAD`,
`+dirty` on an unclean tree. Bottoming is always on; `max_mull` is fixed at 6 — no knobs.)

**Prefer the recipe even here.** For a second machine, the modern form of "chunking" is simply: same
commit, same recipe, **a different `--seed`**, then pool with `MTG_KEEP_MERGE`. Low-R uniform chunks are
no longer generatable.

> **⚠ A second chunk on the SAME MACHINE overwrites the first.** The recipe writes to a fixed path per
> deck (`<stem>.keepmodel.exhaustive.{profile,raw}.json`), so running chunk 2 for the same deck
> silently destroys chunk 1's raw and profile on disk — the merge then has only one input to pool.
> **Commit chunk 1 (as `.gz`) or copy its raw aside BEFORE starting chunk 2.** Recovered once via
> `git show HEAD:<path>.gz | gunzip > /tmp/chunk1.raw.json` only because it had already been
> committed. This does not arise in the cross-machine flow (separate filesystems), which is why the
> handoff section above never mentions it.

**Pooling gates on the PLAY DIGEST, not the commit string** (verified 2026-08-24, Mirrorwing). Two
chunks whose `commit` stamps differed (11 commits apart) pooled fine because `play_digest`,
`bucket_fp`, `deck_fp` and `K` all matched — the merge printed `pooled 2 file(s); 2 distinct
seed_base(s); effective R=60`. So the parity checklist's "same commit" is a *sufficient* condition,
not a necessary one: what must actually match is the play logic those fingerprints capture. Confirm
it the Rule 0 way (the deck's GT keys unmoved by the intervening commits), not by assuming.

**Pooling is the cheap route to `complete`-grade R when `complete` does not fit the window.** Two
`fast` chunks (R30 each, ~10 h + ~11 h) pool to **R=60** — above `complete`'s R40 — for less wall
clock than one `complete` run (36.4 h projected on that deck), and neither chunk ever occupies the
box for longer than a single overnight. Validate the pooled table with the in-game A/B, never the
merge's own `D_opt` (winner's-curse optimistic).

The report prints per-size hand counts, the optimal-vs-static policy gap, the disagreement
decomposition, the label-noise diagnostic, and a **projected-regret-vs-R curve** (extrapolated) — read
it to pick the minimum viable R for the deck.

### R selection

- Keep is robust: **R=20 already captures ~94% of the keep gap** on Slivers (residual label-noise
  regret ~0.004t). R=100 is comfortably definitive.
- Bottoming is **not** robust at low R (next section) — it needs the high-R run.
- **Hard floor: R < 10 cannot produce a runtime profile.** A profile below R=10 is too noisy to be
  usable, so it is *structurally* unshippable — a sub-10 single run (or a partial merge whose pooled
  per-cell R < 10) writes **only a poolable raw chunk**, never a `.profile.json`, and says so loudly. To
  get a profile from low-R rollouts you must **merge chunks up to R ≥ 10** (that is the only path). The
  floor is a hard constant (not env-overridable — an override would just re-arm the footgun). It changes
  no real recipe: `complete` (R40) and `fast` (R30) clear it by a wide margin. The one exemption is the
  offline reconstruction probe (`MTG_KEEP_SYNTH_R`, next-but-one section), a deliberate in-game-A/B
  experiment that is allowed to build a low-R profile.

## Bottoming: always ON (no generation off switch)

Blind exhaustive bottoming is the table's **second purpose** and is baked ON in every generated profile.
There is deliberately **no** generation-time off switch (a bottoming-off profile is a footgun no agent
should be able to ship). What follows is *why* that's safe, and how to confirm it per profile.

The blind exhaustive bottoming (`bottom_keep` = the argmin `(7-m)`-subcomposition) is jointly optimal
*in expectation*, but at low R the argmin mis-ranks near-tie subhands. Measured on Slivers R=20: of 50
d3 games where exhaustive lost to lookahead bottoming, re-scoring the kept subhands at R=400 attributed
**28 to R=20 label noise** (exhaustive kept a genuinely blind-worse hand, mean −0.11t), only 18 to
clairvoyance, 4 ties — i.e. the R=20 "loss" was *mostly fixable R-noise, not clairvoyance*. The
confound correction (see the `bottoming_enabled` note below) later showed that even the residual
"clairvoyance loss" is a **test artifact** (lookahead scored on its peeked library); under the
confounded A/B blind bottoming wins. So the fix is more R (and the confounded A/B as the gate), **not**
shipping bottoming off.

`bottoming_enabled` is **baked into the profile and generation always sets it true** — `MTG_KEEP_BOTTOMING`
is no longer read (the off switch was removed, commit ea2d530). At runtime `BottomCards` follows the profile
flag; `MTG_EXHAUSTIVE_BOTTOM` remains a **3-state A/B override** for *testing only* (unset → follow the flag,
`0` → force off, `1` → force on) — it changes play ephemerally and writes no profile, so it's the safe way to
isolate bottoming in an A/B. Keep is independent of this. **Decks with no exhaustive table fall back to
lookahead bottoming** (byte-identical).

**Why default-on (the confound correction).** Blind exhaustive bottoming is the *theoretically correct*
policy when you are blind to the shuffle — a real player can't peek at the library the way the clairvoyant
lookahead bottomer does (it rolls out the game's actual library and picks the removal best FOR that
library). The naive in-game bottoming A/B is **confounded**: it scores lookahead on the very library it
peeked at, so lookahead "wins" for free. **Remove the peek and the table wins.** Two proofs:
- **Confounded in-game A/B** — use **`MTG_CONFOUND_BOTTOM=3`**, which reshuffles the library *after*
  the bottoming decision AND re-derives the mid-game shuffle salts (`test/keepmodel_burn_confound.sh`).
  **Mode 1 is NOT sufficient and must not be used to fail a table** (2026-09-17): it decorrelates the
  draw order only, leaving `shuffle_salt`/`shuffle_salt_search` pointing at the same mid-game shuffles
  the real game resolves — which the lookahead's rollouts inherit. Worth **0.073t to the lookahead**,
  enough to fail a good table: FiveColour read +0.018t ("loses", 0/16) under mode 1 and **−0.058t
  (WINS, 16/16)** under mode 3, and nearly went back for a 20-day regeneration it did not need. Decks
  that PASSED under mode 1 are still fine — the bar was simply too high. Run
  `test/confound_gate_check.sh` if you touch the bottomer, the confound, the shuffle or the salts.
  See [fivecolour-bottoming-cause.md](../../docs/design/fivecolour-bottoming-cause.md) §7k. Burn
  d5 flipped from blind **+0.076t (naive "loss")** to blind **−0.0098t (win), 11/16 seeds**.
- **R=400 blind-EV probe** (`MTG_SCORE_COMPS`): the table's stored bottom pick IS the blind-argmin over
  fresh shuffles; lookahead's library-specific deviations are blind-*worse* by 0.5–1.9t.
So a low-R attribution "loss" to lookahead is mostly the peek confound plus fixable table R-noise, NOT a
real defect. **Confirm each new profile with the CONFOUNDED A/B** (`MTG_CONFOUND_BOTTOM`) and check that
blind ≥ lookahead. The 2026-09-01 failures on **Dragons (+0.0641t, 0/16)** and **Mirrorwing v3
(+0.1006t, 0/16)** are **ROOT-CAUSED AND FIXED (2026-09-02)** — both were repaired in place, both
gates now pass, and both are adopted. **This paragraph used to say "mechanism unknown"; it is not,
and that stale line caused a later Snow run to be reported to the user as a coin-flip risk it was
not.**

The cause was a **journal-resume bug, not a modelling mystery**: `feed_sub()` sat inside the
producer loop's `if (!refine)` branch, but a journal resume publishes `refs_ready` before the loop
starts, so the floor branch never ran, the fused sub batches were **never drained**, and the run
exited *successfully* with a bottoming table built from **1 rollout per cell** (the probe carry).
Blind bottoming was then argmin-ing over noise.

> **CHEAP PRE-CHECK — do this when a profile is written, not after a 26 h gate.** The sub-cell R
> distribution is diagnostic by itself: `python3 scripts/mullgen_progress.py decks/<Deck>` ("SUB
> bottoming" block). **Sub cells pinned at R=1 ⇒ the bug ⇒ the gate WILL fail.** A mean R near cap
> means the table is real. R=**2** is legitimate (the adaptive floor; Goblins passed there) — it is
> specifically **1** that is the signature. No deck with a properly-sampled sub-table has ever
> failed this gate, now including Snow (mean R 22.83, pass −0.0771t 16/16) which generated across
> **three journal resumes** and so exercises the fixed path directly.

Read `docs/design/confounded-bottoming-gate-failures.md` before re-deriving any hypothesis. There
is no ship-off escape hatch, so a
profile that ever *failed* the confounded A/B would be a signal to fix the bottoming heuristic or raise R
(a modeling/quality problem), NOT to disable bottoming. Note the GT tradeoff: because the *standard* (unconfounded) goldfish metric still rewards the peek, enabling blind
bottoming shows a small win-turn *increase* on mulligan games — a deliberate, honest shift to accept via
per-game audit, not a regression.

## Post-hoc reconstruction: test lower R / adaptive bottoming without re-rollout

Generate the full profile **once**, then reconstruct cheaper variants from its raw sidecar (which stores
per-cell `mean+variance+count`) with **no rollouts** — the full run is a strict superset of every cheaper
variant, so never re-generate a subset. In the merge path (`MTG_KEEP_MERGE`):

| env | effect |
|---|---|
| `MTG_KEEP_SYNTH_R=k`        | resample all tables to R=k → a lower-R profile (the **required-R / keep** question) |
| `MTG_KEEP_SYNTH_SEED=…`     | deterministic RNG seed |

Then A/B each `SYNTH_R` reconstruction against the full profile **in game** with
`test/keep_reconstruct_ab.sh` (attaches via `MTG_EXHAUSTIVE_PROFILE`, no `decks/`/GT churn) to find the
required-R knee. **The reconstruction's reported `D_opt` is winner's-curse optimistic — do NOT rank
variants by it; use the in-game delta.**

**Adaptive vs full BOTTOMING is a different question — do NOT use `SYNTH_BOTTOM_R` for it.** A uniform
resample of every sub-cell to one R corrupts the bottoming `argmin` with noise and over-states the cost
2.6×+ (slivers: real +0.0057 vs `SYNTH_BOTTOM_R=2` +0.236). Use the **offline regret simulator** instead
— it replays the gen's variance-driven refinement (floor → refine argmin cells → refined-only argmin) and
scores on the true means, reproducing the in-game A/B for ~free:

```bash
MTG_KEEP_MERGE=1 MTG_MERGE_INPUTS=<full-bottom.raw.json> \
  MTG_KEEP_SIM_ADAPTIVE_BOTTOM=1 MTG_KEEP_SIM_FLOOR=2 MTG_KEEP_SIM_TRIALS=128 \
  MTG_MERGE_OUT_PROFILE=/tmp/ig.json MTG_MERGE_OUT_RAW=/tmp/ig.raw.json \
  ./build/Release/mtg-analyze <deck> --cards-json src/cards/data/cards.json   # prints regret=+Xt
```

Validated to ±0.0001t on slivers (+0.0058 sim vs +0.0057 in-game). Full recipe + rationale:
[docs/design/mulligan-reconstruct-lower-r.md](../../docs/design/mulligan-reconstruct-lower-r.md).

## Resuming an interrupted run (the "it didn't finish" path)

**Run the identical command again. That is the whole procedure.** There is no resume flag, no driver
script and nothing to remember: the recipe pins the seed, every completed cell is journalled to
`<raw>.journal` as it commits, and startup replays it and skips those cells. A crash/reboot/Ctrl-C loses
only the handful of in-flight cells. Bucketing is not re-derived either (it is cached next to the deck).

```bash
# start ... and resume: the SAME line, whatever happened in between.
./build/Release/mtg-analyze decks/<name>/<name>.cod --cards-json src/cards/data/cards.json \
    --gen-mulligan complete
```

(There used to be a `test/exhaustive_chunked_gen.sh` driver for this. It is **deleted**: its round mode
ran the uniform, non-journalled, barriered path — strictly worse than re-running the recipe.)

**Pooling an interrupted run.** A killed run's journal is itself a valid merge input, so its rollouts are
never stranded — you can ship or pool them without finishing the run:

```bash
MTG_KEEP_MERGE=1 MTG_MERGE_INPUTS="decks/<n>/<n>.keepmodel.exhaustive.raw.json.journal" \
  ./build/Release/mtg-analyze decks/<n>/<n>.txt --cards-json src/cards/data/cards.json
```

**Manual carry (advanced).** A finished raw at a lower R can seed a higher-R run via
`MTG_KEEP_PRIOR_RAW=<that.raw.json>` — **fingerprint-gated**: the carry is refused unless
`bucket_fp`/`deck_fp`/`equiv_seed`/`K` match, and it re-rolls any cells a changed `play_digest` touched.
That gate is the "don't assume it's safe" guard — a play-logic change since the prior invalidates it and
the affected cells are recomputed. (A `recommend` probe needs no flag at all: it is picked up
automatically as the next gen's r=0 slice.)

## Multi-machine handoff (pooling with the secondary machine)

Pooling sums raw sidecars element-wise. It is valid **only** when the runs agree on play-logic, buckets
and deck, with **disjoint** rollout streams — the merge tool enforces this via fingerprints.

**Parity checklist (what makes sidecars poolable):**
1. **Same build/commit** → identical play logic. Secondary must `git checkout <same commit>` and build;
   `MTG_COMMIT=<hash>` must match (merge rejects mismatch).
2. **Same `decks/<name>/<name>.txt` + `cards.json`** → matching `deck_fp`.
3. **Same buckets** → matching `bucket_fp`. Requires the **same committed base `.profile.json`** and
   the **same pinned discovery params** (`MTG_EQUIV_PROBES/THRESHOLD/DEPTH/BUDGET`, `MTG_EQUIV_SEED`,
   `--max-turns`).
4. **Distinct `--seed` (seed_base) per machine** → disjoint continuations. The merge rejects overlap.

**Determinism handshake (do this ONCE before trusting a pool):** both machines run a tiny *identical*
config (same `--seed`, e.g. `MTG_KEEP_ROLLOUTS=2`) and you confirm the raw sidecars
have **identical `bucket_fp` and `deck_fp`** and **byte-identical V** on that shared seed. Only if they
match is cross-machine rollout determinism holding (the shuffle is portable across Linux/Windows, but
verify per pair). Then discard those and run **distinct-seed** production runs.

> **Pin `MTG_KEEP_REFS_OFFSET=0` for the handshake.** At the shipped default (2) the freeze shrink
> target is re-derived on a *timing-triggered* schedule, so a cell sitting on the freeze threshold can
> stop at a different R between two runs of **the same binary and seed** (measured on burn R=10: one
> size-7 cell in 330, ~1 run in 3). That is accepted in production but would make the handshake fail for
> a reason that has nothing to do with cross-machine parity. offset=0 is deterministic by construction.

**Seed allocation:** give each machine a distinct seed prefix (e.g. primary `1xxxxxxx`, secondary
`2xxxxxxx`) and keep a per-deck ledger of used `seed_base`s; the merge's overlap-guard is the backstop,
not the plan.

**Transfer + merge:** the secondary sends back its `<deck>.keepmodel.exhaustive.raw.json`; then:

```bash
MTG_KEEP_MERGE=1 \
  MTG_MERGE_INPUTS="decks/<name>/<name>.keepmodel.exhaustive.raw.json,/path/to/secondary.raw.json" \
  ./build/Release/mtg-analyze decks/<name>/<name>.txt --cards-json src/cards/data/cards.json
  # (bottoming is always baked on -- no flag)
```

The merge rebuilds the policy at the pooled R via the same code the in-run path uses (identical output)
and re-emits a merged sidecar listing all `pooled_seed_bases`, so merges chain.

**Work allocation:** the slow box adds effective-R with no coordination (contribution ~ speed × time;
`1/√R` diminishing). It is usually worth more pointed at a **different / harder deck** than piling R on
one already resolved.

## Validating a profile (A/B)

**`scripts/mullgen.sh` runs all of this for you** — see "The normal path" above. What follows is the
underlying harness, for when you want to re-run one check by hand or diagnose a failure. `KM_MODE=versus`
(with `KM_EXH_A`/`KM_EXH_B`) compares two profiles; `test/keepmodel_pool_ab.py` pools rounds.

```bash
# KEEP: exhaustive keep vs static; bottoming held to lookahead both sides (isolates the keep decision).
KM_DECK=decks/<name>/<name>.txt KM_MODE=keep   bash test/keepmodel_exhaustive_ab.sh
# BOTTOM: exhaustive vs lookahead bottoming; keep held to exhaustive both sides (isolates bottoming).
KM_DECK=decks/<name>/<name>.txt KM_MODE=bottom bash test/keepmodel_exhaustive_ab.sh
```

Reports the paired win-turn delta (B − A) per seed and overall, at the deck's play profile (16 seeds ×
1000 games per arm by default). Negative = the candidate (B) wins. Both arms run in **one pooled
`mtg --batch`**, interleaved seed by seed (per-job `exhaustive_profile` / `exhaustive_bottom` manifest
keys; the old per-arm `MTG_EXHAUSTIVE_PROFILE` / `MTG_EXHAUSTIVE_BOTTOM` env forms are refused alongside
them), and the shared log is split back into `batch_<tag>.log` for the report and the round pooling.

**Early stop (user, 2026-10-08).** The new keep table is normally far ahead of the static rules (*"it
shouldn't even be close"*), so the harness stops a check as soon as the candidate is **clearly better**:
paired t ≤ −8 over at least 4 seed pairs (`test/keepmodel_early_stop.py`; ≤ 0.31% chance of stopping when
the candidate is not better). It is **one-sided** — a candidate that looks worse always runs the full
sample, because a reject quarantines a live profile. On SelesnyaLifegain (keep −0.2345 t) it would have
stopped after 4 of 16 pairs. `mullgen.sh` gives it `TIE_ABS` as a floor (so an early stop never
escalates) and logs a NOTE when a keep check does **not** stop early: that means the table is not clearly
ahead of the static rules, which is unusual and worth reading the per-seed table for.
`KM_EARLY_STOP=0` disables it.

**Diagnosing a bottoming loss (clairvoyance vs R-noise):** identify losing `(seed, gi)` from the two
runs' win dumps (game index is stable — same library both sides), log both with `--log-dir` to read the
kept subhands, then re-score each kept subhand at high R with `MTG_SCORE_COMPS` (parallel scorer;
`MTG_SCORE_FILE` = lines `H:c0,...,cK-1`, `MTG_SCORE_R`). If exhaustive's kept hand is blind-*better* at
high R → clairvoyance (acceptable); if blind-*worse* → R-noise (raise R).

## Adoption

- **Keep:** presence-gated — it takes effect the moment the profile ships. No flag.
- **The GT move, per game:** adopting a table changes hundreds of suite games, and every one still needs
  a verdict before `--accept`. Run `python3 test/keep_adoption_attribution.py <mode> <deck-key>` after
  each tier (from the repo root, before `--accept`). It replays the deck's cases with the run's own
  binary, table off (or `--old-profile` for a regeneration) and on, proves each side reproduces its
  baseline, and classifies every changed game: a different mulligan count, a different bottom, or
  digest-only (the bottomed cards' ORDER, play identical). Anything else is UNEXPLAINED — the table
  leaked into play — and it exits 1. **An UNEXPLAINED game is not yet a leak — replay it singly with the table keeping but
  `MTG_EXHAUSTIVE_BOTTOM=0` (lookahead bottoming).** If that matches the table-OFF digest, the difference is
  the bottoming METHOD's residue on later play (the lookahead's rollouts run before turn 1 even when they pick
  the same bottom), not the table reaching into play. Bruna 2026-10-28, overnight: all 5 unexplained d5 games
  (same hand, same bottom, turn 1 differs) were this. SelesnyaLifegain 2026-10-08, regression tier: 851 changed games =
  636 mulligan count + 206 bottom + 9 order-only, 0 unexplained.
- **Bottoming:** always on (generation bakes `bottoming_enabled=true`; no off switch). It ships with the
  profile; confirm it with the confounded A/B (`MTG_CONFOUND_BOTTOM`, `KM_MODE=bottom`) as a sanity check,
  not a gate. A failure means fix the heuristic / raise R, not disable bottoming.

## Artifacts

- **Commit** the definitive high-R `.profile.json` (and its `.raw.json` for reproducibility / further
  pooling).
- **Do NOT commit** throwaway low-R profiles/sidecars — regenerate at the target R.
- Profiles live in the deck's folder `decks/<name>/` (per repo convention — the decklist,
  profile, and all sibling models share one folder); rollout logs/scratch under `logs/`.
  Commit the gzipped `<name>.keepmodel.exhaustive.raw.json.gz`; the uncompressed raw is gitignored.
