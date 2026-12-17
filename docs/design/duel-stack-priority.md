# A full stack with priority passing for the 1v1 duel engine (design)

Status: DESIGN ONLY (2026-12-12, branch `wip/duel-stack-design`); WP-S0 census measured 2026-12-14.
No engine code is changed by this document.
Base: `feature/control-mode` at 0735d4cb7.

**The USER's question (verbatim):** *"As a side note, have we fully implemented the stack at this point? It is quite
important for 1v1."*

**Short answer: no.** The engine has a stack, but in a duel only the ACTIVE side's own spells (and eight kinds of cast
trigger) use it. The non-active side acts only in seven fixed response windows, plus a handful of special-purpose sites.
In each one it takes one action, and the active side may answer that action once. Activated abilities never go on the
stack. Every trigger except those eight cast triggers resolves inline, and nobody gets priority while it waits. Nobody
ever answers an answer. This document records the present state with file:line references, lists by deck what the gap
costs, designs a general priority loop that fits the two-state duel architecture and the repo's search rules, and gives
a staged plan.

Contents: 1 current state · 2 gap inventory · 3 design · 4 staged plan · 5 open questions for the USER.

---

## 1. Current state (read from code at 0735d4cb7)

### 1.1 The goldfish engine's stack

* **`StackEntry`** (`src/core/GameState.h:147`) has `EntryType { Spell, Triggered, Activated }`. **`Activated` is never
  constructed anywhere in `src/`** (grep: 0 uses). Every activated ability (equip, cycling, pumps, sacrifice outlets,
  Lavamancer, Pyrohemia, loyalty abilities, Aether Vial, fetch lands) resolves at once, inside the action that
  activates it.
* **Triggered entries** (`GameState.h:262-281`, `TriggerKind`) exist for eight kinds only: Cascade, EtbExileFreeCast
  (Breaching Dragonstorm), Demonstrate, ExtraTurn (Emrakul), CastExileTargets / CastDestroyTarget (Ulamog), Ripple,
  CastTeamPump (Decimator). They are pushed by `EffectHandler.cpp` (`:375`, `:1324-1411`). Every other trigger resolves
  inline in the event that fires it, with no stack entry and no priority: enters, attack, dies, landfall, upkeep, "whenever
  you cast", lifegain, chapter abilities. The mtg-ai skill already records this (*"The current engine fires triggered
  abilities immediately rather than queuing them on the stack"*, `.claude/skills/mtg-ai.md:21`).
* **Resolution** is `GameEngine::ResolveStack` (`src/core/GameEngine.cpp:1936`). It pops the top entry (LIFO), resolves
  it through `EffectHandler::Resolve`, then runs `CheckStateBasedActions` and the legend-rule checkpoint after every
  resolution (`:2036-2039`). This part is rules-correct.
* **No priority loop.** In `MainPhase` (`GameEngine.cpp:1250-1281`) the AI casts and resolves one spell at a time. The
  comment there says *"we don't model priority, so this reproduces legal sequential play"*. The active player never
  holds priority, never responds to its own object, and casts instants only inside its own main phases. There are two
  exceptions:
  * a tutor-to-top instant at its own upkeep (`:1063-1146`; also `UpkeepTutorOptions` `:844`);
  * firebreathing and the Lathliss team pump, spent greedily on attackers before blocks (`m_ai.Firebreathe`, `:1579`).
* **The control-mode counter injection** (`ctrlinject::OnSpellResolving`, `GameEngine.cpp:1998`) is the scripted
  passive-opponent counter. It is not a priority model.

### 1.2 How a duel carries the other side

The architecture determines what a stack can be. Each side has its own real `GameState`, and its turn runs on its own
thread. The other side appears in it as PROJECTIONS (`duel::kProjBase` + the owner's card number), with no hand or
library of its own. Changes cross over through a diff channel (`DuelChannel.cpp` `Diff` / `Apply`), and the
projections are rebuilt before each turn (`duel-deferral-audit.md` section 0).

So during X's turn, Y's state is idle and out of date. Anything Y does at instant speed is written as up to three
CLOSURES (`src/ai/duel/DuelResponse.h:15-24`):
* `pay_active`: its cost in X's state;
* `resolve`: its effect in X's state;
* `pay`: its effect in Y's own state, replayed after X's turn by `ApplyResponses` (`DuelRunner.cpp:1771`).

Y's own triggers that X's turn causes (a dies trigger of Y's creature, for example) happen only when the diff is applied
after the turn. The exceptions are a whitelist of cross-side cards that keep their definition in the other state (E3:
Eidolon, Manabarbs, Spellshock, Spirit of the Labyrinth).

### 1.3 The seven generic windows (WP10a-e)

`src/core/DuelResponseHooks.h:33-70` defines `enum class Window` (`:67`). The hook is one thread-local `duelhook::t_window`. The
driver installs it only on X's thread for X's REAL turn, and only when Y's provider names the window before the turn
(`DuelResponseWindows`, `DuelRunner.cpp:4222-4227`). It is cleared afterwards (`:4279-4282`). Everywhere else it is null,
so goldfish, control, mulligan, search and rollout threads never see it.

| window | engine site | when (rules analogue) |
|---|---|---|
| BeginCombat | `GameEngine.cpp:503-507` | beginning-of-combat step after its triggers (CR 507) |
| AfterAttackers | `GameEngine.cpp:1669-1683` | declare-attackers step after its triggers (CR 508.8), before the Wave/Force window `:1684` |
| AfterBlockers | `ai/Combat.cpp:322` | declare-blockers step after blocks and their triggers (CR 509.6) |
| EndStep | `GameEngine.cpp:569-576` | end step after its triggers and the end-step Force window (CR 513) |
| AfterCast | `GameEngine.cpp:1973-1981` | the active side's spell on top, its cast triggers already resolved (CR 117.4). Spells only (`entry.type == Spell`, `!is_copy`) |
| DrawStep | `GameEngine.cpp:1411-1415` | after the draw, before main 1 (CR 504.2) |
| EtbTrigger | `GameEngine.cpp:1984-1993` | a creature SPELL whose card has `self_etb_trigger`, before it resolves. The response is split into a part applied now and an `after_resolve` part (`:2015-2020`), because the engine resolves the enters trigger inline |

The driver's handler is `GenericWindow` (`DuelRunner.cpp:1958-2372`):
1. **Y's menu** is `DuelResponseMenu` on X's real state plus Y's state with this turn's earlier responses paid
   (`BuildWindowMenu`, `:1922`). An empty menu returns at once, byte for byte.
2. **X's answers** come from `DuelCounterMenu` (`:1974-2012`), plus a synthetic "pay {N}" answer to a tax counter.
3. **The search** is `SearchResponse` (`DuelChannel.cpp:1920`, declared `DuelChannel.h:595`). It is a max-min over
   `{pass} ∪ menu` for Y, each option answered by X's `{pass} ∪ answers`. Pass wins ties for both sides (except a
   provider's `wins_ties` option, the USER's always-sweep ruling). K determinisations per leaf share their seeds (common
   random numbers). Every (y, x) leaf is scored, none is pruned.
4. **Information (NC, the USER's 12-11 Q1 ruling).** Under `SideConfig::nc` or a human X, the window is TWO-STAGE. Y's
   choice is searched on `NcModelOf` (`:1945`), a sampled model of X's hand. Then X's answer is X's own search, on X's
   real hand with Y's hidden zones sampled (`answer_search`, `:2195`). A human responder is asked (`duel_window`,
   `:2272`), and a human active side is asked for its answer (`duel_answer`, `AskActiveAnswer` `:987`).
5. **Leaf score.** Each leaf applies the pair in LIFO order (`apply_pair`): X's answer resolves first, then Y's action
   unless it was countered, then the creature SBA, then a counter move if the spell was countered. It then runs the
   window's continuation (the rest of combat, or the spell put back on the stack). The leaf is scored by `FovForecast`
   (`:2901`), a whole-position forecast: the rest of X's turn, then Y's next `fov_turns` turns.
6. **Game end inside a window.** `t_turn_over` (`DuelResponseHooks.h:115-122`) ends the turn at once (CR 704.5a).

**The depth limit is written into the interface.** `DuelResponse.h:121-123`: *"One level deep: the responder does not
answer an answer (a counter war is not modelled ...)"*.

### 1.4 The special-purpose off-turn sites (older than WP10)

* **CombatResponse** (`DuelRunner.cpp:1332`; hook `t_combat_response`, `GameEngine.cpp:1684`): the Parallax Wave exiles
  are searched jointly with blocks, plus Force of Vigor at declare-attackers.
* **CycleResponse** (`:1632`; hook `t_cycle_response`, `ai/AIEngine.cpp:10813`): Force of Vigor in response to an
  Unpredictable Cyclone cycle. It is the ONLY site that responds to an activated ability, and it is card-specific.
* **EndStepResponse** (`:1673`; `t_end_step_response`, `GameEngine.cpp:569`): Force of Vigor at the end step.
* **FovCounterStep** (`:1016`): the active side's counter to a Force of Vigor. One level.
* **Driver-level end-of-turn actions:**
  * `SweepWindow` (`:3589`): the Wave + Opalescence loop at either end step, always-sweep (USER 12-11 Q2);
  * `EndOfTurnFetchCracks` (`:3422`);
  * `EndOfTurnGifts` (`:3522`).
* **Choices made during a resolution, not priority:** `AnnihilatorHook` (`:1559`) and the Vexing Devil choice
  (`:1541-1554`).
* **A dead interface at the design baseline:** `DecisionProvider::DuelWindow`,
  `DuelResponseMenu(..., std::vector<int>&)` and `DuelCounterResponseMenu` had no caller;
  `duelresp::Responder` replaced them. WP-S0 removed them.

### 1.5 What the active side's own search knows about responses

Nothing. X's turn search (TurnSolver) plays against projections and never consults Y's menu. When a real window changes
X's state, the executor drops its committed line and re-plans (`DropCommittedLineForCtrlInject` at every window site).
So X never plays around a counter, never holds mana for its own answer, and never sequences to bait a response. The
duel's race lookahead models only the projected opponent's ATTACKS (`DuelChannel.h:663-690`, S0 "attacks with
everything"), plus X's own Parallax Wave (`LookaheadCfg::respond`). Similarly, the window scorer's forecast runs with
every hook null, so a leaf's value assumes nobody responds after the window. That is a horizon policy, which is
permitted beyond the search window.

### 1.6 Measured cost of today's windows

From one arm of the c11fix5 always-sweep A/B (`build/scratch/duel/c11fix5/ab/batch.err`, 1,257 duels, NC on,
185,596 CPU-s in total, 148 s per duel):

| sites | searched | leaves | CPU-s | share of duel CPU |
|---|---|---|---|---|
| generic windows | 648 | 841 | 1,691 | 0.9% |
| Force of Vigor windows | 732 | 3,342 | 6,773 | 3.6% |

That is about **2.0 CPU-s per leaf** (one `FovForecast`) and about 1.1 searched sites per duel. Almost every potential
site folds for free, because the menu is empty. That fold is the only reason the present cost is small, and section 3.9
is built around keeping it.

**WP-S0 final census (2026-12-14):** 63 set3 N-arm duels, three per opponent deck, Enchanted Evening as A,
NC on at K = 4. Census mode is logging only. Its full gate passed: 4,694/4,694 unit tests (3,733,841 assertions),
23/23 goldfish/control identity jobs, 63/63 byte-identical duel `.wins` and `[duel]` fields, and exactly 126 census
side rows. The measured source is `wip/duel-s0` at `563b1f820`; its five patches landed on
`feature/control-mode` at `4c3324af9`. The batch and reports are in `build/scratch/duel/s0/`.

The run reached **91.61 candidate priority points per duel**: 54.17 at today's kinds and 37.44 at new kinds. The
non-active side's precheck was positive at 20.44 of today's points and 15.10 new points per duel; this is a candidate
filter, not a legal menu or a search rate. Today's provider named 5.51 windows and searched 0.49 per duel in this
fixture. Across 747 turns, 283 (38%) had any positive holder precheck and 5 mixed positive and negative points.
Those five turns disprove an entire-turn fold. The precheck also has false positives (Mind Stone can count its own mana
for its `{1}, {T}` draw ability) and its oracle-trait classifier can miss legal actions. Section 3.9 uses these counts
only to size the number of points; S1 must measure menus and prove the negative fold safe.

#### Per point kind (per duel, both sides' turns; ypre% = share of opened points with a positive holder precheck)

| kind | today | opened | foreign | holder precheck positive (ypre) | ypre % | fetch-only precheck | active precheck positive (steps) | named today | searched today |
|---|---|---|---|---|---|---|---|---|---|
| upkeep | new | 11.86 | 0.00 | 4.49 | 38% | 0.41 | 5.62 | - | - |
| draw | yes | 11.86 | 0.00 | 4.49 | 38% | 0.41 | 5.81 | 0.00 | 0.00 |
| begin_combat | yes | 11.65 | 0.00 | 4.27 | 37% | 0.41 | 4.95 | 0.67 | 0.19 |
| attackers | yes | 3.86 | 0.00 | 1.44 | 37% | 0.17 | 1.86 | 0.57 | 0.10 |
| blockers | yes | 3.48 | 0.00 | 1.06 | 31% | 0.17 | 1.73 | 0.70 | 0.00 |
| damage | new | 3.51 | 0.00 | 1.06 | 30% | 0.17 | 1.73 | - | - |
| end_step | yes | 10.87 | 0.00 | 3.98 | 37% | 0.38 | 4.27 | 0.43 | 0.00 |
| cast | yes | 12.10 | 0.00 | 4.95 | 41% | 0.41 | - | 3.08 | 0.14 |
| etb_spell | yes | 0.37 | 0.00 | 0.24 | 65% | 0.02 | - | 0.06 | 0.06 |
| cast_trig | new | 2.54 | 0.05 | 1.32 | 52% | 0.02 | - | - | - |
| activated | new | 14.68 | 0.00 | 5.98 | 41% | 0.46 | - | - | - |
| loyalty | new | 0.05 | 0.00 | 0.03 | 67% | 0.02 | - | - | - |
| t_enters | new | 0.89 | 0.00 | 0.51 | 57% | 0.03 | - | - | - |
| t_etb_watch | new | 0.41 | 0.00 | 0.19 | 46% | 0.05 | - | - | - |
| t_landfall | new | 0.92 | 0.00 | 0.60 | 66% | 0.03 | - | - | - |
| t_dies | new | 0.00 | 0.00 | 0.00 | 0% | 0.00 | - | - | - |
| t_upkeep | new | 1.75 | 0.00 | 0.44 | 25% | 0.05 | - | - | - |
| t_attack | new | 0.84 | 0.00 | 0.46 | 55% | 0.03 | - | - | - |
| t_chapter | new | 0.00 | 0.00 | 0.00 | 0% | 0.00 | - | - | - |
| **today total** | | 54.17 | 0.00 | 20.44 | 38% | 1.98 | | 5.51 | 0.49 |
| **new total** | | 37.44 | 0.05 | 15.10 | 40% | 1.27 | | 0.00 | 0.00 |

#### Per opponent deck (per duel; 'EE active' = EE's turns, the opponent holds; 'opp active' = the opponent's turns, EE holds)

| deck | duels | EE active: opened today / new | holder precheck positive today / new | searched today | turns, holder-positive turns, mixed | opp active: opened today / new | holder precheck positive today / new | searched today | turns, holder-positive turns, mixed |
|---|---|---|---|---|---|---|---|---|---|
| antilife | 3 | 20.7 / 12.7 | 6.3 / 4.0 | 0.00 | 16, 5, 0 | 29.0 / 19.3 | 23.7 / 16.3 | 0.67 | 17, 14, 0 |
| boars | 3 | 27.3 / 16.3 | 1.7 / 1.0 | 0.00 | 18, 1, 0 | 28.3 / 19.3 | 23.3 / 16.0 | 0.67 | 18, 15, 0 |
| burn | 3 | 15.0 / 13.0 | 0.0 / 0.0 | 0.00 | 11, 0, 0 | 21.7 / 15.0 | 1.3 / 0.7 | 0.00 | 12, 1, 0 |
| creature_giving | 3 | 30.3 / 14.0 | 0.0 / 0.0 | 0.00 | 19, 0, 0 | 25.7 / 16.0 | 10.0 / 6.3 | 0.00 | 18, 7, 0 |
| critter | 3 | 26.7 / 20.3 | 0.0 / 0.0 | 0.00 | 17, 0, 0 | 30.0 / 20.7 | 16.3 / 11.3 | 0.67 | 17, 9, 0 |
| cyclone | 3 | 32.3 / 21.0 | 16.3 / 13.7 | 0.67 | 24, 11, 0 | 35.0 / 30.3 | 20.0 / 18.0 | 0.00 | 24, 12, 0 |
| dragons | 3 | 29.0 / 22.0 | 3.3 / 2.3 | 0.00 | 20, 3, 1 | 29.0 / 17.3 | 22.3 / 12.3 | 0.67 | 20, 15, 0 |
| elementals | 3 | 17.0 / 9.7 | 5.3 / 3.3 | 0.00 | 11, 3, 0 | 22.3 / 19.7 | 5.7 / 4.0 | 0.00 | 13, 4, 0 |
| galadriel | 3 | 17.7 / 9.3 | 0.0 / 0.0 | 0.00 | 14, 0, 0 | 17.3 / 8.3 | 14.0 / 7.0 | 0.00 | 15, 12, 0 |
| giants | 3 | 34.0 / 25.7 | 0.0 / 0.0 | 0.00 | 23, 0, 0 | 27.7 / 13.3 | 13.3 / 5.7 | 0.00 | 21, 11, 0 |
| hydras | 3 | 27.3 / 18.0 | 0.0 / 0.0 | 0.00 | 19, 0, 0 | 28.0 / 16.3 | 15.3 / 9.0 | 0.67 | 19, 10, 0 |
| landfall | 3 | 38.0 / 35.3 | 7.3 / 10.0 | 0.00 | 23, 4, 0 | 28.3 / 31.0 | 23.0 / 28.3 | 2.00 | 21, 16, 0 |
| merfolk | 3 | 24.0 / 17.0 | 9.0 / 7.3 | 0.33 | 17, 6, 0 | 31.0 / 20.3 | 17.7 / 11.3 | 0.67 | 17, 9, 0 |
| merfolkturns | 3 | 26.0 / 16.3 | 9.0 / 5.3 | 0.00 | 18, 6, 0 | 35.3 / 24.0 | 11.0 / 8.3 | 0.67 | 20, 7, 0 |
| mill | 3 | 27.0 / 15.7 | 4.0 / 2.0 | 0.33 | 17, 3, 0 | 27.7 / 19.7 | 14.7 / 11.0 | 0.00 | 17, 9, 0 |
| modernrwburn | 3 | 13.7 / 8.3 | 0.0 / 0.0 | 0.00 | 9, 0, 0 | 21.0 / 15.3 | 10.7 / 8.3 | 0.00 | 11, 6, 0 |
| onedropburn | 3 | 19.3 / 26.0 | 16.7 / 24.7 | 0.00 | 12, 10, 0 | 25.7 / 19.7 | 9.3 / 7.7 | 0.00 | 14, 6, 0 |
| pd | 3 | 32.7 / 18.7 | 0.0 / 0.0 | 0.00 | 23, 0, 0 | 29.0 / 13.7 | 18.0 / 8.7 | 0.00 | 22, 14, 0 |
| snow | 3 | 39.0 / 29.0 | 5.7 / 6.3 | 0.00 | 26, 5, 2 | 40.7 / 25.7 | 30.3 / 19.3 | 0.67 | 25, 19, 0 |
| spirits | 3 | 25.3 / 14.7 | 13.3 / 8.0 | 0.00 | 18, 10, 1 | 31.7 / 24.0 | 14.3 / 10.3 | 1.00 | 18, 9, 1 |
| stompy | 3 | 25.0 / 20.3 | 0.0 / 0.0 | 0.00 | 16, 0, 0 | 26.0 / 14.0 | 17.0 / 9.0 | 0.67 | 17, 11, 0 |

### 1.7 The gaps, verified in code

| # | gap | evidence |
|---|---|---|
| G1 | No priority for **activated abilities** (one card-specific exception, the Cyclone cycle) | `EntryType::Activated` unused; no hook at any activation site |
| G2 | No priority for **non-ETB triggers** (attack, landfall, dies, upkeep, chapter, cast triggers). The AfterCast window opens after the cast triggers have resolved | `GameEngine.cpp:1973` (window after the triggers); `TriggerKind` list |
| G3 | **EtbTrigger only for a creature SPELL** with `self_etb_trigger`. A put (Natural Order, Vial, Genesis Wave, Defense of the Heart, Ilharg) opens no window | `GameEngine.cpp:1984` |
| G4 | **One level of response**. A counter war, two stacked activations (Hexcatcher x2), or a reply to the answer are not modelled | `DuelResponse.h:121-123`; `SearchResponse` is depth 2 |
| G5 | **The non-active side takes ONE action per window** (no stacking two objects; no second action after its first resolves) | `RespSearchResult{ y, x }` |
| G6 | **The active side never holds priority** and has no instant-speed actions of its own outside its main phases (no tricks after blocks, no responding to its own trigger). Its answer menu is counters only (`opresp::Answers`, via `DuelBase.h:176`) | `MainPhase` comment; `DuelBase.h:176` |
| G7 | **No upkeep window** for the non-active side | `Window` enum (the earliest is DrawStep) |
| G8 | **The non-active side's own triggers mid-turn** resolve only after X's turn, in Y's state (apart from the E3 whitelist) | `ApplyResponses`, channel `Apply` after the turn |
| G9 | **The active side's turn search is response-blind** (section 1.5) | TurnSolver never reads `duelresp` |
| G10 | **Menus cover few cards.** BeginCombat is used only by Ranger-Captain. EE's menu returns at once at BeginCombat and EtbTrigger (`EnchantedEveningDuel.cpp:619`) and does not answer a spell that targets a Wave (`:720`). EE has no Force of Vigor at AfterCast. Nothing is cast from exile (Light Up the Stage) | the files cited |
| G11 | **Goldfish-premise timing inside combat.** Firebreathing and team pumps are spent before blocks and before the defender's windows (`GameEngine.cpp:1579`, ahead of `:1669`) | as cited |

G1-G9 are STRUCTURAL: they need new engine priority points, the exchange, or the channel. G10 is MENU work on windows
that already exist. G11 is a goldfish premise that a duel breaks. It is in the same family as the E7 target folds.

---

## 2. Gap inventory by deck

Method: three read-only inventory agents read each decklist, the `cards.json` entry for every card, the shared menu
(`src/ai/duel/OpponentResponses.{h,cpp}`, "OR" below), each deck's duel class, and EE's menu
(`src/ai/duel/EnchantedEveningDuel.cpp`, "EED"). Impact is a JUDGEMENT read from code, not a measurement. HIGH means it
changes who wins in plausible games of that matchup. "Kind" says what closes the gap:
* M = menu work on an existing window;
* S = needs a structural item (G1-G9);
* C = a card or engine bug outside priority.

### 2.1 Ranked across the suite (highest expected win-rate impact first)

| rank | gap | decks | kind | bias today |
|---|---|---|---|---|
| 1 | **Unpredictable Cyclone cycles only in its own main phase.** In real play it cycles at EE's end step (Emrakul a turn earlier, attacking in the extra turn), and cycles again in response to EE's Force of Vigor on Cyclone (each cycle resolves while Cyclone is still there). The active side's answer to the Force is counters only (`FovCounterStep`, `DuelRunner.cpp:1016`) | UC | EOT cycle: M (EndStep). Cycle-in-response: S (G1, G6) | pro-EE |
| 2 | **Emrakul / Kalonian Hydra at beginning of combat.** EE could Wave Emrakul before annihilator 6 triggers, or Kalonian before it doubles. The window exists, but EE's menu is empty there (`EED:619`). In response to annihilator EE could Wave its own permanents and then let the Wave leave (not offered; `AnnihilatorHook` lets the Wave exile attackers only) | UC, HYD | BOC: M. Annihilator: S (G2) | anti-EE |
| 3 | **No response to an activated ability.** Equipping Lightning Greaves (EE should Wave the creature in response, before shroud); Steelbane Hydra's destroy (EE should dump the Wave on the Hydras, which return 0/0 and die); Ajani's 0 (a sweeper); Lavamancer and Pyrohemia on their own turn | GNT (HIGH), HYD (HIGH when it happens), DRG, BOARS, PD, 1DB, CL | S (G1) | anti-EE |
| 4 | **EE has no Force of Vigor at AfterCast.** EE cannot destroy Tainted Remedy in response to Aria of Flame (10 life gain becomes 10 damage) or Fiery Justice (a 10-point swing) | AL | M | anti-EE |
| 5 | **Opponents' answers to EE's sorcery-speed turn are missing from the menus.** Critter Lifegain's Unexpectedly Absent tucking Enchanted Evening in response to Calming Verse (otherwise the Verse wipes all of CL); Hydras' Steelbane as a responder; Spirits' Skyclave Apparition put by Aether Vial at instant speed (excluded by `PutUnsupported`, OR:72) | CL (HIGH), SPI (HIGH), HYD (MED) | M (AfterCast / EndStep) | pro-EE |
| 6 | **Merfolk Turns' tappers on EE's turn.** Rishadan Dockhand taps EE's enchanted land in EE's upkeep. Tapping Merfolk on EE's turn feeds Deeproot Pilgrimage (a 1/1 hexproof token per tap event). Silvergill Douser shrinks an animated attacker | MT | Dockhand: S (G7). Tappers: M (EndStep / AfterAttackers) | pro-EE |
| 7 | **Vodalian Hexcatcher stacking.** Several sacrifices in a row make the tax {N}. Today it is one sacrifice per spell, and none at all when EE can pay {1} (OR:750-760) | MER | S (G4, G5) | pro-EE |
| 8 | **EE's Wave saves at EtbTrigger, and against removal of the Wave itself.** Foundation Breaker, Massacre Wurm, Voracious Hydra, Shriekmaw / Acidic Slime, Skyclave; two Waves guarding each other (USER 12-12). Puts open no window at all (G3) | LFE, CG, HYD, PD, SPI, STO, LND | M (existing windows), S (G3 for puts). **Placed only: the EE-defence audit agent owns these** | anti-EE |
| 9 | **Utvara Hellkite's attack trigger is made at combat damage** (`ai/Combat.cpp:940-944`), so a Dragon Waved after attackers wrongly makes no 6/6. Under the rules the trigger is on the stack at declaration, before EE's priority | DRG | C (+ G2) | pro-EE |
| 10 | **Flash and instant-speed threats on EE's turn.** Snow's Ice-Fang Coatl (an EOT draw, a deathtouch flash blocker); Skred (variable damage is excluded, OR:65); Sink into Stupor's permanent mode at EE's end step (bounce the Wave, so the Merfolk return able to attack); Stompy's Call of the Wild at EE's end step | SNOW, MER, STO | M | pro-EE |
| 11 | **Cast triggers before resolution.** Herald of Ilharg's damage trigger; Raggadragga's untap + pump; the Ulamog cast triggers (EE could Wave-blink or sacrifice a Grove target). AfterCast opens after they have resolved | BOARS, UC | S (G2) | anti-EE |
| 12 | **The active side's combat tricks** (G6, G11). Firebreathing and the Lathliss pump spent before blocks (information and mana given away); Vial a lord in after blocks; Boros Charm's double strike; prowess off an after-blocks Bolt; a fetch crack for landfall after blocks | DRG, GNT, MER, SPI, MRW, BRN, 1DB, LFE, LND | S (G6) + C (G11) | mixed |
| 13 | **EE answering the responder's burn on EE's own turn** (Wave-save the targeted body). EE has no `DuelCounterMenu` beyond counters | 1DB, BRN, MRW, DRG, GNT | M (EE's answer menu). Placed: EE-defence agent | anti-EE |
| 14 | **Draw-go: unspent counter mana goes into instant draws or cycling at EE's end step** (Visions of Beyond, Fractured Sanity cycling, Brainstorm, Long-Term Plans, Frost Augur, Scrying Sheets) | MIL, UC, SNOW | M (EndStep) | pro-EE (slight) |
| 15 | **Upkeep-trigger responses.** Defense of the Heart (EE could Wave its own creatures below three); Marit Lage's Slumber; Primordial Hydra's doubling | CG, SNOW, HYD | S (G7, G2) | mixed |
| 16 | **Counter war depth.** Remand on EE's Force of Vigor, then EE pitches a second Force | UC | S (G4) | pro-UC |

Rows 1, 3, 6, 7, 11, 12 and 15 need the structural work in section 3. Rows 2, 4, 5, 10, 13 and 14 are menu work on
windows that exist today (see WP-M1 in section 4). Row 8 belongs to the parallel EE-defence agent. Row 9 is a card
timing bug that the structural work will expose.

### 2.2 Per-deck tables

"Side" says who lacks priority: R = the deck as RESPONDER on EE's turn; A = the deck as ACTIVE side (holding priority, or
answering EE's response); EE = EE responding to this deck's object. "Now" is what the engine gives today.

#### 1 Drop Burn
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Lightning Bolt (4), Fireblast (3), Needle Drop (2) | face at EE's end step; kill an attacking or blocking body | `BurnOptions` (OR:473): creatures only if lethal, face only at EndStep. Fireblast's land cost only when lethal (OR:546) | R ok. EE Wave-save against these on EE's turn: none (EE has no answer menu) | LOW |
| Grim Lavamancer (3) | ping on EE's turn; ping a blocker after blocks; in response to a Wave on itself | R: `PingOptions` (OR:580). A: a main-phase action only. EE cannot respond to the activation (G1) | EE, A | MED |
| Monastery Swiftspear (4) | prowess from an instant after blocks | no active-side instant after blocks; a responder's burn never fires prowess (`SpellEffects.h:63431`, active player only) | A | LOW |
| Vexing Devil (4) | EE Waves it while its enters trigger waits | EtbTrigger opens; EE offers the loop sweep only (EED:619) | EE | LOW |
| Sunbaked Canyon (2) | sacrifice-to-draw at EE's end step | not offered (the menu reads the hand only) | R | LOW |
| Chain Lightning, Rift Bolt, Skewer at a body | sorceries | EE AfterCast Wave-save (EED:694-743) | placed (EE-defence agent) | (that agent) |

#### Burn
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Lightning Bolt (4), Shard Volley (4), Skullcrack (4) | as above | `BurnOptions`; Volley's land only when lethal | R ok | LOW |
| Searing Blood (4) | kill a body (+3 to EE) on either turn | R: `BurnOptions` (death rider OR:563). On its own turn: EE AfterCast Wave-save | placed | (that agent) |
| Searing Blaze (4) | own turn with landfall (3 + 3); the USER: its creature half is dodged by the Wave, the player half still resolves (CR 608.2b) | R: excluded (`IsInstantBurn`, OR:60). EE: the AfterCast menu returns when a target is a player (EED:714), so the dodge is not offered | placed; R | LOW (R) / that agent |
| Light Up the Stage (4) | a Bolt / Volley / Blood exiled by it is castable on EE's turn | the menu reads the hand only | R | LOW-MED |
| Monastery Swiftspear (4), Goblin Guide (4), Eidolon (4) | as in 1DB; Eidolon is a cross-side trigger (E3, modelled) | as above | A | LOW |

#### Modern RW Burn
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Lightning Bolt (4), Lightning Helix (1), Skullcrack (2) | as Burn | `BurnOptions` | R ok | LOW |
| Boros Charm (4) | 4 to the face at EE's end step; indestructible against Calming Verse or Force; double strike after blocks | face: `BurnOptions`; indestructible: OR:879 (R) and OR:1057 (A), only against a destroy spell; double strike never | A | LOW |
| Searing Blaze (3), Eidolon (3), Guide (4), Swiftspear (4), Sunbaked Canyon (4) | as Burn | as Burn | as Burn | LOW |

#### Dragons
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Utvara Hellkite (3) | per attacking Dragon a 6/6, triggered at declaration, before EE's Wave | made at combat damage, only from attackers still in combat (`Combat.cpp:940-944`) | C, EE | MED-HIGH (pro-EE) |
| Scourge of Valkas (4), Inferno of the Star Mounts (3) | pump after blocks; pump as a blocker; EE responds to the enters ping | blocker: `FirebreathOptions` (OR:685). Attacker: pumped before blocks (G11). Ping: face only | A, EE | MED |
| Lathliss, Dragon Queen (3) | {1}{R} team pump after blocks, or for blockers | attacker: G11; blocker: not offered | A, R | LOW |
| Lightning Greaves (1) | EE Waves the creature in response to the equip | no window (G1) | EE | MED |
| Dragon Tempest (4) | ping per Dragon entering | inline, face only | EE | LOW |
| Lightning Bolt (4) | responder burn | `BurnOptions` | R ok | LOW |
| Glorybringer (2) | exert: 4 to a creature (EE would Wave-save) | exert not modelled | C | LOW |

#### Giants
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Lightning Greaves (3) | equip {0} onto Inferno Titan, Behemoth or Flinger; EE Waves in response, before shroud | no window (G1). The hasty, shrouded creature then dodges EE's combat Wave and the loop | EE | **HIGH** |
| Inferno Titan (4) | {R} pumps; 3 divided on enters and on attack; EE responds | pumps: G11 / `FirebreathOptions`. Enters: EtbTrigger opens, EE offers the loop only. Attack trigger inline (`GameEngine.cpp:1451`), face only | A, EE | MED |
| Surtland Flinger (2) | attack trigger: sacrifice and fling; EE Waves the fodder | inline before AfterAttackers (`GameEngine.cpp:1650`) | EE | LOW-MED |
| Pyroclasm (2) | sweeper; EE Wave-saves | `MassThreat` (EED:381) | placed | (that agent) |
| Lightning Bolt (4) | responder burn | `BurnOptions` | R ok | LOW |

#### Landfall Elementals
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Foundation Breaker (1 + Harbinger target) | enters: destroy an EE enchantment; EE Waves the target in response | EtbTrigger opens; EE offers the loop only | placed | MED-HIGH (that agent) |
| Fury (2) | Vial / Soulstoke put during combat; EE responds | put excluded (`PutUnsupported`, OR:72); its divided damage hits nobody (R2-45) | R, EE | MED |
| Aether Vial (3), Incandescent Soulstoke (1) | flash blockers, a lord after blocks, an EOT deploy; Soulstoke at EOT | `PutOptions` (OR:379): after attackers, after blockers (lords), end step; Soulstoke after attackers only (OR:420) | R partial | LOW-MED |
| Akoum Hellhound, Brushfire Elemental, Mossborn Hydra (4 each) + Terramorphic, Myriad (4 each) | crack a fetch after blocks for landfall | main phase only (A); EOT crack only (R) | A, R | MED |
| Fulminator Mage (1) | instant sacrifice: destroy a nonbasic | never offered (R2-38) | A, R | LOW |

#### Prevent Damage
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Pyrohemia (1) | pings on EE's turn; on its own turn EE Wave-saves in response | R: `PingOptions` after blockers / EndStep. A: main phase; EE gets no window (G1) | EE | LOW-MED |
| Rolling Earthquake (4) | X sweep; EE Wave-saves | `MassThreat` (EED:387) | placed | (that agent) |
| Dina, Soul Steeper (2+2), Vito, Thorn of the Dusk Rose (3+1) | Dina's sacrifice pump in response or after blocks; Vito's team lifelink on blockers | main phase only | A, R | LOW-MED |
| Shriekmaw, Acidic Slime (sideboard via Living Wish) | enters destroy; EE Waves the target in response | EtbTrigger opens; EE offers the loop only | placed | LOW-MED |

#### Merfolk
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Vodalian Hexcatcher (4) | flash; sacrifice Merfolk to counter a noncreature spell unless {1}, STACKED for {N}; flash blocker or EOT deploy | one sacrifice per spell, none if EE can pay (OR:932-1005, prune OR:756); no plain flash cast | R | **HIGH** |
| Sink into Stupor (2) | spell mode (ok); permanent mode at EE's end step: bounce the Wave so the exiled Merfolk return untapped and ready | spell mode: OR:889. Permanent mode: main phase only | R | MED-HIGH |
| Aether Vial (4) | a lord after blocks on its own attack; use it in response to Force or O-Ring | `PutOptions`: nothing at AfterCast; no active-side after-blocks priority | A, R | MED |
| Phantasmal Image (4) | Vial it in as a copy; it is sacrificed when targeted by the Wave | put excluded; the sacrifice trigger is not modelled | R, C | LOW |
| Tide Shaper (4) | EE Waves it in response to its kicked enters | EtbTrigger opens; EE offers the loop only | EE | LOW |

#### Merfolk Turns
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Rishadan Dockhand (4) | {1},{T}: tap EE's land in EE's upkeep (2 mana under Utopia Sprawl / Wild Growth); a Pilgrimage token per tap | own main phase only; no upkeep window (G7) | R | **HIGH** |
| Deeproot Pilgrimage (4) + Silvergill Douser (3), Tidal Warrior (4), Merfolk Sovereign (4) | tap Merfolk on EE's turn for tokens; Douser -X/-0 on an attacker | none on EE's turn | R, A | **HIGH** |
| Seahunter (4) | {3},{T}: put a Merfolk at EE's end step | main phase only | R | MED |
| Svyelun of Sea and Sky (1) | ward {1} on other Merfolk (a triggered tax on each Wave activation) | not modelled | C, S | MED |
| Wanderwine Prophets (4) | EE Waves the champion target in response | champion is not `etb_*`, so no window | EE | LOW-MED |
| Aether Vial (2) | as Merfolk | as Merfolk | A, R | LOW-MED |

#### Mill
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Counterspell (4), Drown in the Loch (4) | counter EE's key spells | OR:889-930 (AfterCast) | ok | none |
| Drown (destroy mode), Fatal Push (2) | kill an animated attacker during EE's combat or at EOT | not offered (the menu covers damage instants only) | R | LOW-MED |
| Visions of Beyond (4), Fractured Sanity cycling (4), Archive Trap | draw-go: hold counter mana, spend it at EE's EOT | main phase only | R | MED |
| Archive Trap (4) | free on EE's turn after EE searches | folded to Mill's next untap (`GameEngine.cpp:625-628`) | R | LOW |
| fetches + Crabs; Oboro | instant landfall mill | own turn only | R | LOW-MED |

#### Unpredictable Cyclone
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Unpredictable Cyclone (4) + Street Wraith (4), Curator of Mysteries (4) | cycle at EE's EOT (Emrakul a turn earlier); cycle in response to Force on Cyclone | main phase only; the Force answer is counters only | R, A | **HIGH** |
| Emrakul (4), Ulamog CH attack | EE Waves Emrakul at BOC; EE protects its permanents in response to annihilator | BOC menu empty (EED:619); `AnnihilatorHook` exiles attackers only | EE | **HIGH** |
| Ulamog CH / IG cast triggers | EE Wave-blinks or sacrifices a Grove target in response | the triggers resolve before AfterCast (G2) | EE | MED |
| Remand (4) | counter EE's spell or Force; EE pitches a second Force | OR:889 (R), FovCounterStep (A), one level | EE (G4) | LOW-MED |
| Brainstorm (4), Brainsurge (4), Long-Term Plans (1) | draw-go at EE's EOT while holding Remand | main phase only | R | MED |

#### Spirits
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Skyclave Apparition (3) via Vial | Vial in at EE's EOT or in response to Opalescence; exile Wave / Opalescence / Presence | put excluded (OR:72); EE's answer to its enters is the loop only | R, EE | **HIGH** |
| Aether Vial (4), White Orchid Phantom (1) | EOT Spirits, flash blockers, a lord after blocks, in response to Force | `PutOptions` partial; Phantom excluded | R, A | MED |
| Mausoleum Wanderer (4) | Vial a Spirit first to grow X, then sacrifice | OR:1007 (R), one option per window | R (G5) | LOW-MED |
| Shacklegeist (1) | tap an animated attacker or blocker | not modelled | C | LOW |
| Drogskol Captain (4) | (static, not priority) hexproof for other Spirits | not modelled; EE's Wave / O-Ring / Force can target them | C | MED-HIGH (noted, outside this design) |

#### Snow
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Ice-Fang Coatl (4) | flash at EE's EOT (draw), or as a deathtouch blocker | no flash casts in the menu | R | MED-HIGH |
| Skred (4) | kill an animated attacker | excluded (variable damage, OR:65) | R | MED |
| Frost Augur (4), Scrying Sheets (4) | activate at EE's EOT | main phase only | R | MED |
| Marit Lage's Slumber (4) | EE Forces it in response to the upkeep trigger | no upkeep window; EE's end-step Force usually comes first | EE (G7) | LOW |
| Rimescale Dragon (1), Abominable Treefolk (4) | tap + ice; enters | not modelled / loop only | C, EE | LOW |

#### Galadriel
No priority gaps: every card is sorcery speed or a mana source. Galadriel's scry chain needs no response.

#### Anti-Lifegain
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Aria of Flame (4), Fiery Justice (2) with Tainted Remedy (4) / Plague Drone (4) | EE destroys Remedy (Force) or Waves the Drone in response to the gain | AfterCast opens, but EE has no Force there (G10) | EE | **HIGH** |
| Swords to Plowshares (3) | exile an attacking body on EE's turn (+ damage under Remedy) | main phase only (NOT OFFERED, OR.h) | R | MED |
| Invigorate (4) | free +4/+4 (3 to EE under Remedy); a block trick; dumped in response to a Force on Remedy | main phase only | R, A | MED |
| Enlightened Tutor (1) | EE's end step | own-upkeep cast | R | LOW |

#### Boars
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Herald of Ilharg (4) | EE Waves it while its cast-trigger damage waits | cast triggers resolve before AfterCast (G2) | EE | MED |
| Raggadragga (3) | EE Waves the target of the 7+ cast trigger | G2 | EE | LOW-MED |
| Lightning Greaves (1+1) | EE Waves in response to the equip | G1 | EE | LOW-MED |
| Ilharg (4) | attack trigger puts a creature in | AfterAttackers covers the put creature | ok | LOW |
| (sideboard) Lightning Bolt (2); Territorial Boar, Nessian Boar and Archetype of Endurance are NOT in `cards.json` | | | C (card data) | none in the main deck |

#### Creature Giving
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Defense of the Heart (4) | EE responds to the upkeep trigger (Wave its creatures below three, or Force) | no upkeep window (G7) | EE | MED |
| Massacre Wurm (3) | EE Waves the bodies the -2/-2 would kill, then blinks them back | EtbTrigger: loop only; `MassThreat` does not read `etb_opp_creatures_debuff`; a put Wurm opens nothing (G3) | EE (placed) | MED |
| Crop Rotation (4), Enlightened Tutor (3) | at EE's end step | own turn / own upkeep | R | LOW |

#### Critter Lifegain
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Unexpectedly Absent (3) | tuck Enchanted Evening in response to Calming Verse; tuck Wave or Opalescence at EOT | main phase only; AfterCast exists, but the menu lacks it | R | **HIGH** |
| Ranger-Captain of Eos (1) | the lock on EE's turn (ok); sacrifice on its own turn to stop EE's instant Force | covered on EE's turn (OR:1035); not on its own turn | A | LOW |
| Heliod, Sun-Crowned (2) | lifelink a blocker on EE's turn | main phase only | R | LOW |
| Ajani, Strength of the Pride (1) | 0: exile EE's creatures; EE Waves in response | loyalty abilities open no window (G1) | EE | MED |

#### Hydras
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Steelbane Hydra (1) | instant destroy of an artifact / enchantment (e.g. Enchanted Evening in response to Calming Verse); EE dumps the Wave on the Hydras in response | main phase only (`cards.json` note); EE gets no window (G1) | R, EE | **HIGH** when it happens |
| Voracious Hydra (4) | EE Waves the fight target in response | EtbTrigger: loop only | EE (placed) | MED |
| Kalonian Hydra (4) | EE Waves it at BOC, before the doubling | BOC: EE's menu is empty | EE | MED |
| Primordial Hydra (4) | EE responds to the upkeep doubling | G7 | EE | LOW |
| Lightning Greaves (1) | as Giants | G1 | EE | LOW-MED |

#### Landfall
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Evolving Wilds (3), Terramorphic (1), Myriad (4), Khalni Heart Expedition (4) | crack on EE's turn for a surprise landfall blocker | main phase only | R | LOW-MED |
| Terastodon (1) | EE Waves the targets of its enters | not modelled against EE (C); a put opens no window | C, EE | MED once modelled |

#### Stompy Surprise
| card (n) | real instant-speed play | now | side | impact |
|---|---|---|---|---|
| Call of the Wild (2) | activate at EE's end step | own main phase only | R | MED |
| Worldly Tutor (4) | EE's end step | own-upkeep cast | R | LOW |
| Craterhoof (2), Ghalta (1), Terastodon (2) via Natural Order | EE answers the enters trigger | a put opens no window (G3) | EE | LOW-MED |
| World War Hulk (2) | EE Waves the chapter target | no chapter window | EE | LOW |

#### Enchanted Evening (its own priority needs)
| ability | real play | now | gap |
|---|---|---|---|
| Parallax Wave (a fade counter: exile a creature) | at ANY priority point | AfterCast (saves, sweeper `MassThreat`), AfterBlockers (saves), AfterAttackers (lords + `CombatResponse`), the loop sweep everywhere (EED:516) | nothing at BOC or EtbTrigger except the loop (EED:619); no answer when the Wave itself is targeted (EED:720); nothing against abilities, cast or attack triggers, upkeep or chapter (G1, G2, G7) |
| Wave + Opalescence loop | own and opponent's end steps; any window | `SweepWindow`, always-sweep | (EE-defence agent) |
| Sterling Grove (sacrifice: tutor) | opponent's end step; in response to removal | own-upkeep tutor; `GroveOption` against a targeted or threatening spell | not against an ETB or an ability; end-step mana timing LOW |
| Force of Vigor (pitch) | any priority point | cycle (Cyclone), declare attackers, end step | not at AfterCast (row 4), not at upkeep, not as an answer to the opponent's response |
| EE as the ACTIVE side answering a response | Wave-blink a body in response to a Bolt; a second Force after a Remand | counters only (EE has none) | G4, G6 |

### 2.3 The USER's defensive lines (placed; a separate agent audits them)

The USER, 12-12 (verbatim): *"The combo can be used defensively. Removal cannot hit any enchantment creature with
Parallax Wave and Opalescence out because you can exile in response and after exile parallax wave to bring it back. Even
sweepers are not capable of fully wiping the board, because Parallax Wave can guard other enchantments leaving only the
two cards Parallax Wave and Opalescence on board. Since Opalescence is not a creature a creature sweeper will only kill
Parallax Wave in this situation. Also, with two Parallax wave one can defend the other."* Follow-up: *"So they aren't
particularly weak against burn in that way. The only way the deck is weak against burn is in taking face damage. Also note
that Searing Blaze can be confounded this way."* And: *"You can't exile Auras because they aren't creatures."*

Which priority point each line needs, and whether it exists today:

| line | trigger event | priority point it needs | exists? |
|---|---|---|---|
| exile the targeted body, then let the Wave leave and return it | removal SPELL on the opponent's turn | AfterCast | yes (EED:694-743; the menu returns if a Wave is a target, EED:720) |
| same | removal from an ENTERS trigger of a cast creature (Breaker, Shriekmaw, Voracious) | EtbTrigger | the window exists; EE's menu is empty there (EED:619) |
| same | an enters trigger of a PUT creature (Natural Order, Vial, Defense of the Heart) | a trigger on the stack | no (G3) |
| same | an ACTIVATED ability (Steelbane, Lavamancer, Pyrohemia, equip-then-shroud) | an ability on the stack | no (G1) |
| same | burn on EE's OWN turn (the responder's window) | EE's answer as active side | no (EE has no answer menu; G6) |
| sweeper: Wave the other enchantment creatures; only the Wave dies | sweeper spell | AfterCast (`MassThreat`) | yes for spells; Massacre Wurm (enters, G3 for puts) and Ajani's 0 (loyalty, G1) no |
| two Waves guard each other | anything targeting a Wave | the priority point of that object | AfterCast: not answered (EED:720); ability / trigger: no window |
| Searing Blaze's creature half dodged, player half resolves (CR 608.2b) | Searing Blaze cast | AfterCast with a partly-legal spell | not offered (EED:714 returns when a target is a player) |

Most of this is menu work for that agent. The rows marked "no" need the structural sites of WP-S1 / WP-S2.

---

## 3. Design: a general priority loop for a two-state duel

### 3.1 Requirements

From the rules (`.claude/skills/mtg-rules.md` "Stack & Priority", CR 116, 117, 405, 603, 608):
* the active player receives priority first in each step that has priority (CR 117.3a), and again after each resolution
  (117.3b);
* a player who casts a spell or activates an ability receives priority again (117.3c). A player who passes hands it to
  the next player (117.3d);
* the top object resolves only when both players pass in succession (117.4, 405.5). If the stack is empty when both
  pass, the step ends;
* triggered abilities go on the stack the next time a player would receive priority, active player's first (APNAP,
  603.3b). They can be responded to like anything else;
* a spell or ability whose targets are all illegal on resolution does nothing (608.2b). A partly legal one does what it
  can.

From this repo's hard rules (CLAUDE.md):
* **no greedy pick inside the search window**: every priority decision with search depth left is SEARCHED. A provider
  may restrict or order a menu, never choose from it;
* **"do nothing" is always an option**: pass is a candidate at every priority node, for both players. That covers the
  active player too, whose pass means "let it resolve" or "end the step";
* **a budget may re-price work, not make a line unfindable**: at `--budget-ms 0` every priority exchange is complete.
  Finite budgets stage the work; they never refuse a line;
* **no unbudgeted-only change**; **delete, don't lever** (no default-off flag gating a missing searched capability);
* **non-clairvoyance** (USER 12-10 / 12-11): no decision reads the other side's hand. Each side knows the other's hand
  SIZE and its revealed cards, and samples the rest (K joint samples, the nck work);
* **split == in-process** (USER: *"We do need the duel-viewer to act the same as normal play."*);
* **the human is asked, never decided for** (USER Q5: *"It should look at what it thinks the best play is, but then
  adjust to what I actually do."*).

### 3.2 Where priority passes, and which points open

A priority POINT is a moment where some player would receive priority. In the duel engine, X's turn passes through
them in this order. "Today" says what each one maps to now.

| point | rules | holder order | today |
|---|---|---|---|
| upkeep (after the upkeep triggers are on the stack) | 503 / 117.3a | X then Y | none (G7) |
| draw step after the draw | 504.2 | X then Y | DrawStep (Y only) |
| main phase, stack empty, X passes to end the phase | 505 / 117.4 | Y | folded (below) |
| beginning of combat | 507 | X then Y | BeginCombat (Y only) |
| declare attackers, after the attack triggers | 508.8 | X then Y | AfterAttackers + CombatResponse (Y only) |
| declare blockers, after the block triggers | 509.6 | X then Y | AfterBlockers (Y only) |
| combat damage (first-strike step and regular step) | 510.4 | X then Y | none |
| end of combat | 511 | X then Y | none (folded, below) |
| end step after its triggers | 513 | X then Y | EndStep, EndStepResponse, SweepWindow (Y; X only through SweepWindow) |
| cleanup, only if something triggered | 514.3a | X then Y | none |
| **every object put on the stack** (a spell, an activated ability, a trigger) | 117.3b-c | its controller, then the other | AfterCast (X's spells, Y only), EtbTrigger (some creature spells), CycleResponse (one ability) |

**Folds.** A fold is a sound dominance: it removes a point only when acting there is never better than acting at a
later point that stays open. Each fold is stated in code, and each gets a unit test with the counterexample shape it
excludes.
* **Y at the end of main 1 with an empty stack is folded into beginning of combat.** Anything Y does there, it can do at
  BOC with the same information, minus X's chance to answer at sorcery speed. Exception: an effect that lasts until end
  of phase. No card in the gauntlet has one, and the fold checks for it.
* **Y at the end of main 2 is folded into the end step**, for the same reason.
* **End of combat is folded into main 2 / the end step**, except for "at end of combat" triggers (none in the suite; the
  fold checks).
* **X's priority with an empty stack at the start of a step** is part of X's own plan for its main phases. In combat
  steps it is the active menu (section 3.6). A step where neither side has a legal action costs one cheap check, nothing
  more.
* **X responding to its OWN object with no foreign object above it** is folded into acting after that object resolves.
  The exception is an action whose value needs the object still on the stack: a Fling with an evoke trigger waiting,
  cycling in response to its own Cyclone trigger, or a pump in response to its own fight trigger. The active menu offers
  those explicitly, as the provider names them.

**The empty-menu fold is the load-bearing cost control.** A point opens only when the holder's cheap precheck (the
`DuelResponseWindows`-style mask, extended to all points) says it may have a legal action. An opened point with an empty
menu returns before anything is copied. The precheck is a candidate filter, not proof that a legal action exists:
for a `{T}` ability, its mana test must exclude mana from that same permanent (for example, use
`AvailableManaPool(g, &host)` for Mind Stone's draw ability). The S0 census also does not prove that its oracle-trait
list covers every legal action. S1 must prove that a negative precheck implies an empty menu, or build the menu on
those paths before folding them.

### 3.3 The stack in a two-state duel: native and foreign objects

**The stack lives in the ACTIVE side's real state.** Its entries are of two kinds:
* **NATIVE**: X's own `StackEntry` (spell, cast trigger, and from WP-S1 on, an activated-ability or trigger entry of
  X's). X's engine resolves it (`EffectHandler::Resolve`).
* **FOREIGN**: an object of Y's (a response). It is represented in X's state by a `StackEntry` with
  `controller_index == 1` and `type` Spell / Activated / Triggered, holding the source card (a projection number when
  the source is on the battlefield), the targets by card number, and an opaque `foreign_id`. The resolution behind it is
  Y's.

**Owner decides, owner resolves.** The player who controls an object chose it on its own information. When the object
reaches the top and both players have passed, its CONTROLLER resolves it:
* in-process, by running the option's `resolve` closure on X's state (as today);
* in the split, by asking Y's process to resolve it on a scratch import of X's state at that moment, and applying the
  returned state patch. The patch is the self-verifying `StatePatchOf` / `ApplyStatePatch` of the window split
  (`duel-proc-split-plan.md`, status of 12-11). This generalises `window_after`.

Y's own-state part (`pay`) is queued for `ApplyResponses` exactly as today.

**Virtual stack sites for the engine's inline resolutions.** The goldfish engine resolves activated abilities and most
triggers inline, and that code is lockstep with its rollout twin in TurnSolver. Rewriting it to queue real stack
entries would put every goldfish game at risk for no goldfish gain. So WP-S1 takes the shape EtbTrigger already proved
(`GameEngine.cpp:1984-1993`, `t_after_resolve`). At each inline resolution site, BEFORE the effect is applied and only
while the duel hook is installed, the engine builds a descriptor `StackEntry` (type, source, targets) and opens the
priority point. A response is then applied in one of three ways:
* it changes the board the effect will act on: applied now;
* it acts on the object's own source: `after_resolve`;
* it makes the object's targets illegal: the engine skips or shrinks the effect, which needs a `CanStillResolve(entry,
  state)` re-check at each site (CR 608.2b).

**Attack triggers need one declaration-time snapshot across helper categories.** All abilities that trigger from the
same attacker declaration exist before either player receives priority. The current `GameEngine::RunCombat` helpers
run in a chosen resolution order and derive their sources from the live `atk_idx`; that order must not become the
trigger-creation order. Before the first attack-trigger descriptor opens, record every triggered object's source,
controller, relevant attacking event and choices made as it goes on the stack. Later helpers resolve those records
in the engine's established order and re-check only what resolution requires. Re-finding `atk_idx` after a response
updates who remains in combat; it must never erase a trigger that already fired. For example, removing Inferno Titan
in response to Beastmaster Ascension must not erase the Titan's damage trigger, and removing Tectonic Giant in
response to Titan must not erase the Giant's modal trigger. Test such cross-helper removals before landing an
attack-trigger priority point.

#### Declaration batch required before the first attack-trigger point

`GameEngine::CombatPhase` currently calls the attack helpers in resolution order from
`ApplyAttackQuestCounters` through `FireAttackSacFling`, then opens `AfterAttackers`. The first S1 point cannot be
inserted into that sequence until the entire trigger batch is captured immediately after `NoteAttacksDeclared`.
The capture must use the declared attackers and the battlefield **as they were at declaration**, before quest
counters or any other trigger resolves. Store stable card numbers and trigger kinds, controller, event count, and
any mode/target chosen as an object goes on the stack; never store battlefield indices, pointers, or a reference to
the mutable `atk_idx`. A source leaving combat or the battlefield later does not erase its trigger. At resolution,
re-find only objects the effect actually needs and re-check target legality (`CanStillResolve`).
Freeze event predicates as well: Harbin's five-Soldier count, Militia's Pride's nontoken attack, Raggadragga's
mana-ability attacker, and Adaptive Omnitool's attachment to its attacking host are facts of declaration. A
response that changes those facts later cannot retroactively undo the trigger.

The capture inventory spans these existing helper groups (the grouping is for implementation review, not a change
to their current resolution order):

| Trigger source at declaration | Existing resolution helpers that must consume the captured batch |
|---|---|
| Nonattacker permanents watching an attack | `ApplyAttackQuestCounters` (Beastmaster Ascension), `FireMilitiaPrideTokens`, `AttackUntapManaAttackers` (Raggadragga's grant), `ApplyAttackThresholdTeamPump` (Harbin), the player-scoped Adeline branch of `FireAttackCreateTokens`, and `FireAttackEquipDigHand` (the attached Adaptive Omnitool owns the trigger) |
| Attacker's own counter, damage, modal, search and choice triggers | `ApplyAttackHoneCounters`, `ApplyAttackTriggerDamage`, `ApplyAttackModalTriggers`, `ApplyAttackChooseOneTriggers`, `FireAttackLandSearch` |
| Attacker's token, put, reanimate, pump and sacrifice triggers | `FireAttackOneOrMoreTokens`, `FireAttackPutFromHand`, `FireAttackReanimate`, the self-attacking branches of `FireAttackCreateTokens`, `ApplyAttackDoubleTeamCounters`, `ApplyAttackSelfPumps`, `ApplyBattleCry`, `ApplyAttackLifegainTeamPump`, `FireAttackSacFling` |
| Attacker's denial, draw, untap, Aura and Equipment triggers | `ApplyAnnihilator`, `ApplyAttackExileDefenderTop`, `ApplyAttackDrawTriggers`, `ApplyGoblinGuideAttackTriggers`, `AttackUntapSnowFires`, `FireAttackGatherAuras`, `FireAttackAttachEquipment`, `FireAttackDigAttach` |

`FireCombatLandSearchCracks`, `ApplyCombatAuraSwap`, `ApplyCombatTransforms` and `Firebreathe` are in-combat
activations, not members of this attack-trigger batch. `FireUtvaraAttackTokens` is an attack trigger owned by an
Utvara Hellkite that need not itself attack; it is still fired inside `ResolveCombatDamage`. S1 must capture it at
declaration and move its resolution before the
`AfterAttackers` point, with the rollout twin kept in lockstep. Goblin Lackey's put is a **combat-damage** trigger
and stays in that later batch. `FireMilitiaPrideTokens` and Raggadragga show why a snapshot of attacker cards alone
is insufficient: an enchantment or other watcher can own an already-created trigger even when it leaves before its
helper runs.

Before enabling any attack-trigger priority point, test cross-helper removal in both directions: remove Inferno
Titan in response to Beastmaster Ascension and remove Tectonic Giant in response to Titan. Add a watcher case
where the nonattacker source leaves after declaration, a source-removed-but-source-independent effect, a target
that becomes illegal before resolution, and an Utvara token that arrives before blockers. Keep goldfish and rollout
lockstep; the Utvara timing correction is a separate behavior-changing commit with its own digest audit. With the
hook null, the descriptor scaffold itself must be byte-identical. This is a gate for the attack-trigger migration,
not a reason to suppress individual trigger priority.

**Beginning-of-combat triggers have the same cross-helper requirement.** `GameEngine::CombatPhase` calls
`FireBeginCombatAttach` (Ardenn) before `FireXenagosCombat`. The S1 prototypes snapshot sources inside each helper,
then open priority before the next helper runs. If a response to Ardenn removes Xenagos, the later Xenagos scan misses
an already-triggered ability. Capture both helpers' source cards, controller and chosen targets from the beginning-of-
combat board before the first descriptor opens. Resolve the records in the established helper order, re-finding only
objects needed at resolution and re-checking target legality; a source that left does not cancel its trigger. Xenagos's
target is chosen from the pre-Ardenn board, while its +X/+X amount reads that target's power when the Xenagos trigger
resolves. Test Ardenn-response removal of Xenagos, a chosen Xenagos target that leaves or becomes illegal, and a
target whose power Ardenn changed before Xenagos resolves. The null-hook path must keep the current goldfish/rollout
digest before the BOC S1 points land.

Goldfish and control never see a descriptor (the hook is null). The trade-off is stated: an object resolved inline
cannot have OTHER objects of its own controller put above it, only the other player's responses and their answers.
Section 3.2's own-object fold shows that loses nothing in the gauntlet except the named exceptions. Those go through
the active menu as explicit "respond to my own X" options.

**Y's triggers that fire during X's turn (G8)** are FOREIGN TRIGGERED objects. Y's process decides which of its triggers
an event fires. Two shapes are possible (open question Q3):
* (a) after each event batch in X's state, ask Y "what of yours triggered?" (in-process, a call into Y's provider on a
  scratch; in the split, a round trip per batch);
* (b) a whitelist of trigger kinds that matter mid-turn (dies / leaves triggers that deal damage or make blockers,
  Pilgrimage tokens, ward), with everything else left as today (after the turn). This is the E3 whitelist idea extended
  from statics to triggers.

**APNAP** (603.3b): X's triggers from a batch go on first and Y's foreign triggers above them, so Y's resolve first.

### 3.4 The exchange: a recursive priority search

`SearchResponse` (depth 2) generalises to **`SearchPriority`**, a recursive search over one stack:

```
Node(state S, stack T, holder h, passes p, level L):
  if p == 2:                          // both passed in succession
     if T empty: return Continue(S)   // the point closes; the turn continues (the window's continuation)
     S' = Resolve(top(T), S) ; SBA(S') ; if game over -> terminal
     return Node(S', T - top, ACTIVE, 0, L)          // CR 117.3b: X gets priority after a resolution
  menu = Menu(h, S, T)                // h's legal actions here (provider-restricted), on h's information set
  candidates = {pass} ∪ menu          // pass ALWAYS first; wins ties (or a USER-ruled wins_ties option)
  for c in candidates:
     if c == pass: v = Node(S, T, other(h), p+1, L)
     else:         v = Node(PayCost(c, S), T + c, h, 0, L+1)   // CR 117.3c: the actor gets priority back
  return best for h (max for Y's score when h = Y, min when h = X; the same zero-sum read as today)
```

* **This is today's window at level <= 2.** For Y's option y and X's answer x, the leaves are exactly `apply_pair`'s
  LIFO order (x resolves, then y unless it is countered), followed by the continuation. With every menu at the existing
  windows unchanged and the depth capped at 2, WP-S2 must reproduce today's choices byte for byte. That is its first
  gate.
* **Stacking (G5)** falls out of 117.3c: after Y acts it holds priority, so a second Hexcatcher sacrifice is a level-2
  node of Y's. OR:756's prune ("no tax counter when the payer can pay") is sound only for a single counter. Once
  stacking exists, the prune applies to the LAST tax in a stack, and the provider must restate it.
* **Re-priority after a resolution (117.3b)** is what lets X, after its answer resolves, act again with Y's response
  still on the stack. Today's window cannot express that.
* **Termination**: every non-pass candidate spends a resource (a card, mana, a counter, a sacrifice, a tap). A provider
  menu must never offer an action whose cost is already paid in this exchange, and a unit asserts it. So the tree is
  finite.
* **Transpositions**: identical (S, T, h, p) reached by different orders share a score (a hash of the public state plus
  the stack). This matters for pass-pass paths and for commuting actions.

**The scorer stays as it is.** `Continue(S)` runs the window's continuation and the `FovForecast` whole-position score.
Inside the forecast every hook stays null, which is the permitted horizon policy (nobody responds beyond the window).
Scoring one leaf costs about 2 CPU-s (section 1.6), which is why section 3.9 matters.

### 3.5 Information: each level on its owner's information set

The two-stage window (USER Q1 / Q5) generalises level by level:
* **The real decision at a node** is made by the node's holder, searching the remaining exchange with ITS OWN hand real
  and the other side's hidden zones SAMPLED. The deeper nodes of the other player are min/max nodes over that player's
  menu as built on the sample. This is `NcModelOf` with the known hand cards fixed (`nc_known`, the nck work) and the
  hand size exact.
* **Then the other player makes its real decision at the next node**, on its own information, after the first choice is
  public. The model's guess about it is discarded (as `res.x` is discarded today).
* **K samples.** The holder's search scores every candidate on the SAME K joint samples of the other side's hidden
  zones, and the best aggregate wins (the nck expected-value design; USER Q3: *"we sample all unknown cards at once a
  certain number of times"*). This replaces a single sample, which the USER called out (*"you might sample a hand with
  none [sweepers] and assume you can go wide"*).
* **Remembered reveals and inference** (USER 12-11 ~11:40) apply unchanged. A card revealed in a priority exchange (a
  cast counter, a revealed Hexcatcher) is public and stays known. *"If they had this they would have played it"* (for
  example, a pass with counter mana up when a counter was obviously right) is likelihood weighting of samples. The nck
  design already owns that (its scope B), and priority passes are a new evidence source for it, not a new mechanism.
* **Determinism**: every node's seed is `FovSeed(window seed, point ordinal, level, holder)`, so the same seeds give the
  same duel at any thread count, and the split derives identical seeds.

### 3.6 Both sides' turn searches and the other side's responses

There are three levels of response awareness. They are layered, and each later one needs the earlier ones.

1. **Response-blind plan, real exchange (today's model, extended).** X's TurnSolver plans as now. At every real priority
   point the exchange of 3.4 runs, and if anything changed X re-plans (`DropCommittedLineForCtrlInject`). Cheapest. X
   never plays around anything.
2. **The active menu (G6).** X's own instant-speed actions at points inside its turn: combat tricks after blocks,
   firebreathing after blocks (which retires the G11 pre-block greedy, a goldfish premise invalid in a duel), a Vial
   lord after blocks, a fetch crack for landfall, a reply to Y's response (a pump or a Wave-blink, not only a counter).
   These are SEARCHED nodes of X in the exchange, with pass first. The provider supplies the menu
   (`DuelActiveMenu`, the active twin of `DuelResponseMenu`; `DuelCounterMenu` folds into it).
3. **Response-aware planning (G9; play-around).** Inside X's TurnSolver, each X cast (and each attack declaration) is
   followed by a RESPONSE NODE: the exchange of 3.4, run on X's model of Y (Y's provider class, Y's hidden zones
   sampled on the same K samples as the nck root decision), with pass first. Its leaves continue X's own search, so no
   new scorer is needed. This is what makes X:
   * hold {1} against an untapped Hexcatcher;
   * cast its bait first;
   * keep Counterspell mana (Mill);
   * cast Opalescence when Merfolk is tapped out.

   The cost is a branching factor of (1 + |model menu|) per cast node, and the model menu is EMPTY most of the time
   (nothing castable in the sample, or no mana), so most nodes fold.

   It must live in both the executor and the rollout, as every TurnSolver decision does (the lockstep twins). It is a
   PLAY change: validate it, accept the GT, and keep no lever (*"delete, don't lever"*). Whether to build it at all is
   open question Q1, because it is the one large cost item.

The no-greedy rule holds at all three levels. Every decision with depth left is a search node over `{pass} ∪ menu`, and
providers only restrict and order. Beyond the horizon the forecast's policy is "nobody responds", which is permitted.

### 3.7 The wire (two-process duel)

Today: `window` (Y's process runs `GenericWindow` on a scratch import of X) with a nested `window_hand` fetch of X's real
hand after Y's choice is fixed, plus `window_after` (`DuelSplit.inc`, `duel-proc-split-plan.md` 12-11 status). Under
owner-decides / owner-resolves this becomes:

| message | direction | content | replaces |
|---|---|---|---|
| `priority` | active -> holder's process (when the holder is the non-active side) | `ExportOf(X)` (already carries `stack` and `limbo`), the point (step, ordinal), the stack as records, the passes so far | `window` |
| reply `pass` / `act` | holder -> active | `act`: a stack-object record `{foreign_id, kind, source number + name, targets by number, mode / X / chosen values, label}` plus the cost patch (`pay_active` applied on the scratch, as a `StatePatch`) | `window` reply y + stage-1 patch |
| `resolve` | active -> controller's process | `ExportOf(X)` at the moment the object is on top and both passed, plus the `foreign_id` | `window_after`, and the `resolve` half of the window reply |
| reply | controller -> active | a `StatePatch` (self-verifying; an uncovered change is a named `gap`) plus out-parameters (`countered` object ids, remapped targets, `turn_over`) | as today |
| `triggers` (Q3 shape a) | active -> other | the event batch (zone moves, damage, life, taps) as records | new |
| reply | other -> active | foreign triggered objects to push (APNAP) | new |

**X's own decisions never leave X's process.** In the exchange search X needs Y's options and their effects. It gets
them from its own model of Y: an instance of Y's provider class in X's process, fed only Y's public state and Y's sampled
hidden zones. The `xmodel_` mechanism exists today for the other direction. So the search makes no round trips, and only
REAL decisions and REAL resolutions cross the wire. The present design ran X's answer search in Y's process (with
`window_hand`) because Y's closures could not cross. With a model of Y in X's process, that inversion goes away, and so
does the hand transfer: no hand ever crosses. This is the "window_eval" alternative of the split plan, made cheap by
the model.

In-process the SAME roles hold, through the in-process peer (`LocalPeer` / `peer_fb`): X searches on its model of Y,
and Y's real closures resolve Y's real objects. That keeps `split == inproc`, and the existing `peer_fb` emulation keeps
isolating the wire.

### 3.8 The human side in the viewer

* **`duel_priority`** (generalising `duel_window` and `duel_answer`, `DuelHuman.h:30`): asked whenever the human holds
  priority AND has at least one legal action. The frame shows the stack top-first (controller, source, targets), the
  step, and both public boards. Options are `Pass` (index 0, the default) plus the human's menu. The human's menu is the
  same candidate list the search would consider, so the viewer and engine play are one code path.
* **The human's own turn.** Casting stays on the claude-play choosers. After each of the human's own objects, the human
  is offered "respond to your own <object>" only when the active menu is non-empty for it (the own-object fold of 3.2).
* **Auto-pass and stops.** If every legal action were a prompt, a combat would be a dozen clicks. The viewer needs
  MTGO-style stops (open question Q2). The engine side is unchanged by them: an auto-passed point is the human passing.
* **The engine never decides for the human** (Q5): when the engine is the responder against a human X, its level-1
  choice is searched on its model of the human's hand, and every later level the human holds is asked.
* `references/` is untouched by all of this. Viewer code lands only through the primary checkout (CLAUDE.md viewer
  rules).

### 3.9 Cost to search, and the budget rule

**Where the cost comes from.** A point's cost is (opened) x (searched, i.e. menu non-empty) x (leaves) x (K) x (~2 CPU-s
per leaf). The earlier c11fix5 sample had about 1.1 searched sites per duel and spent 0.9% + 3.6% of duel CPU at its
generic and Force windows (section 1.6). The final S0 census measured **54.17 opened kinds today plus 37.44 new kinds**
per duel: 91.61 total, or 1.69x today's opened-kind count in its 63-duel fixture. It also measured 20.44 and 15.10
precheck-positive candidates respectively, while today's actual menus searched only 0.49 points per duel in that
fixture. A positive precheck is not a legal menu, and the classifier's negatives are not yet proven sound. Thus the
former 5-10x opened-point multiplier and 3-6 searched-point / 10-25% CPU projections are not supported measurements;
S1 must record exact non-empty legal menus and leaf counts at the new points before a cost prediction is credible.
Matchups with instant-speed decks remain the most likely cost drivers, as the per-deck S0 table shows. Level 3
(response-aware planning, 3.6) is still an independent unknown because it multiplies TurnSolver nodes rather than
forecast leaves. Its own package must measure that cost.

**The budget rule decides the shape.** *"A budget may re-price work, it may not make a line unfindable"*, and *"waves are
the sanctioned way to get a lossy lever's win legitimately"*:
* **At `--budget-ms 0`** every point opens, every exchange is searched to termination (3.4 is finite), and every leaf
  gets the model budget. Nothing is refused.
* **At a finite budget the exchange is admitted in WAVES BY DEPTH.**
  * Wave 1 is today's shape: every candidate of the holder, answered only by pass.
  * Wave 2 adds the other side's answers (today's level 2).
  * Wave k adds level k.

  A wave runs only while the point's share of the deciding side's play budget remains. The share is the existing
  `FovForecastMs` formula (`DuelRunner.cpp:878`): B / (leaves x 2 x fov_turns), generalised to the exchange's leaf
  count. A level that is not admitted is NOT assumed away by a pick. Its nodes score as "both pass from here", which is
  the horizon policy. Raising the budget admits the deeper levels proportionally. This is the per-link price shape the
  CLAUDE.md example calls GOOD (`MTG_EQUIP_ROUTE_NODE_UNITS`): inert at unlimited budget by construction.
* **Turn-complete preference** (USER 10-06): the response nodes for THIS turn's points are admitted before any next-turn
  depth in the forecast. That means the forecast's own turns are priced after the exchange's admitted waves, not
  before.
* **No unbudgeted-only part.** Every piece runs at every budget. The suite's budgeted tiers exercise it, and the
  unbudgeted backstop rows smoke the complete exchange.
* **Collapses that are always on** (sound, so they default ON per *"collapse wasted search unconditionally"*): the empty
  menu fold, the step folds of 3.2, the transposition share of 3.4, identical-option folds (two Bolts at the same
  target), and a tapped-before-untapped sacrifice dominance (as OR does now).

### 3.10 How the existing windows migrate

| today | becomes |
|---|---|
| `Window::BeginCombat / AfterAttackers / AfterBlockers / EndStep / DrawStep` | step points of 3.2 with an empty stack, Y holding after X passes |
| `Window::AfterCast` | the point after X's spell is put on the stack. From WP-S1, X's cast triggers each get their own point ABOVE the spell (CR 603.3), so Y can respond to Herald's trigger and then to the spell |
| `Window::EtbTrigger` + `after_resolve` | the descriptor point of an enters trigger (3.3), for spells AND puts (closes G3) |
| `t_cycle_response` (`CycleResponse`) | the descriptor point of the cycling ability. FoV-vs-Cyclone becomes an EE menu option, and Cyclone's "cycle again in response" an active-menu option |
| `t_end_step_response` (`EndStepResponse`), `SweepWindow`, `EndOfTurnFetchCracks`, `EndOfTurnGifts` | options in each side's menu at the end-step point (Y's as responder, X's in the active menu) |
| `t_combat_response` (`CombatResponse`: the Wave jointly with blocks) | the Wave stays an option at the declare-attackers point. Its leaf still runs the block search (blocks are a turn-based action, not priority, CR 509.1), so the joint coupling is kept as a leaf continuation, as `ResolveRestOfCombat` does now |
| `FovCounterStep` | level 2 of the exchange |
| `SearchResponse` | `SearchPriority` at depth <= 2 (the byte-identity gate) |
| `duel_window`, `duel_answer` | `duel_priority` |
| `AnnihilatorHook`, the Devil choice | unchanged: choices made during a resolution, not priority. Annihilator's TRIGGER gets a point first (row 2's protect-in-response) |
| `DecisionProvider::DuelWindow` and its two methods | deleted (dead) |

### 3.11 What stays approximate, stated

* Native objects resolved inline cannot have their own controller's later objects above them, except through the
  explicit active-menu options (3.2, 3.3).
* Triggers of the non-active side mid-turn follow the answer to Q3.
* The forecast scorer is response-blind beyond the window (the horizon policy).
* Mana abilities and special actions never use the stack (CR 605.3a, 116.2). That is correct, and `Option::answerable`
  already encodes it.

---

## 4. Staged plan

Gates used below:
* **U**: units (`test/unit`), including new ones per point, per level and per fold;
* **I**: goldfish / control identity 23/23 vs the parent binary (every hook null outside duels);
* **D**: the duel default identity (300 duels byte-identical) where a package is meant to be play-neutral;
* **SP**: `split == inproc` (== `peer_fb`) on gap-free duels, with `window` / `priority` gaps 0;
* **AB**: a paired duel A/B on the 21-deck gauntlet (or the decks that move), reported per deck with flips each way.
  It is a play change, so every moved game is traced to a taken option.

Every package runs under the box rules (one big process; `box_lane.sh` for small jobs), on its own `wip/duel-<wp>`
branch and worktree.

| WP | content | depends on | gates | size |
|---|---|---|---|---|
| **S0 census (landed)** | Count, per duel and per point kind, the potential priority points and those with a positive cheap holder precheck; no legal menu or search is built. Delete the dead `DecisionProvider::DuelWindow` interface | none | U, I, D (logging only) | S (2-3 days) |
| **M1 menus on existing windows** (provider lane, parallel to S) | rank 2 BOC (EE Wave on Emrakul / Kalonian); rank 4 EE Force at AfterCast; rank 5 Unexpectedly Absent / Steelbane / Skyclave Vial put; rank 10 Ice-Fang flash, Skred, Sink's permanent mode, Call of the Wild at EOT; rank 1's EOT cycling for Cyclone; rank 14 draw-go. EE-defence items are left to that agent | none | U, I, AB per deck that moves | M (1-2 weeks; items independent) |
| **S1 priority points** | one hook `duelhook::t_priority(PrioritySite)` replacing `t_window`, migrated byte-identically. New points: upkeep, combat damage, cast triggers above the spell, descriptor points for activated abilities and inline triggers (attack, enters for puts, landfall, dies, upkeep, chapter, loyalty), each with `CanStillResolve` (608.2b). Menus stay empty for the new points | S0 | U, I, D, SP | L (3-4 weeks; many engine sites) |
| **S2 the exchange** | `SearchPriority` (3.4): recursion, 117.3b/c, stacking, transpositions, depth waves under the budget share (3.9), owner-decides / owner-resolves in-process, K samples (with nck). Depth capped at 2 must reproduce `SearchResponse` byte for byte | S1; nck landed | U, I, D at cap 2, SP, then AB (Merfolk, Cyclone, Spirits, Mill) uncapped | L (3 weeks) |
| **S3 wire** | `priority` / `act` / `resolve` messages, a model of the other side's provider in each process, no hand transfer; retire `window_hand` | S2 | U (codec + a recorder per message), SP | M (2 weeks) |
| **M2 structural menus** | rank 1 Cyclone cycling in response to the Force; rank 3 EE against Greaves / Steelbane / Ajani / Lavamancer / Pyrohemia; rank 6 Dockhand upkeep + tappers / Pilgrimage; rank 7 Hexcatcher stacking (restate OR:756); rank 11 Herald / Raggadragga / Ulamog cast triggers; rank 15 upkeep responses; fix Utvara's trigger timing (rank 9, C) | S1 (+ S2 for stacking) | U, I, AB per deck | M-L |
| **S4 active menu** | `DuelActiveMenu`: X's tricks after blocks; firebreathing / Lathliss moved after blocks (retires G11); own-object responses the provider names; EE's Wave-save as an answer | S2 | U, I (G11's retirement is duel-only: the goldfish keeps its proven-dominant pre-damage pump), AB | M |
| **S5 human priority** | `duel_priority`, stops and auto-pass (per Q2), stack display; lands in the primary checkout for the USER | S2, S3 | U, viewer smoke, SP with a human stub | M |
| **S6 foreign triggers** | Y's mid-turn triggers on X's stack, in the shape chosen at Q3 | S1, S3 | U, I, SP, AB | M (whitelist) / L (general) |
| **S7 response-aware planning** | response nodes inside TurnSolver (3.6 level 3), executor + rollout twins, K samples | S2, S4; USER answer to Q1 | U, I, D-off-impossible (it is a play change), AB on all 21 decks, cost report | XL (4-6 weeks) |

### M1 rank 4: Force of Vigor against Tainted Remedy

At `AfterCast` for Aria of Flame or Fiery Justice, EE can destroy an opposing Tainted Remedy before the spell's life
gain resolves. Under Enchanted Evening, Force may also target Plague Drone; without it, a live Parallax Wave can exile
the Drone. The menu must offer each legal target set and payment (mana or each distinct legal green pitch), with pass
still searched. A Force option is a spell: its definition and card number must reach the active side's counter menu.
Its removal changes battlefield indices, so the pending spell's surviving targets must be re-found by object number.

The resource path is the constraint to solve before adding the option. `BuildWindowMenu` makes an owner-state copy with
earlier response costs applied; `GenericWindow` scores an option through its `pay` closure and queues that closure for
the real owner state. Existing Force windows separately reserve a card in `RespCtx::fov`, record the cast in
`fov_cast`, and pay it in `ApplyResponses`. A new menu option that only removes Force in `pay` would leave `fov` live,
allowing a later Force window to cast that same card again. A generic option and a `fov_cast` record for the same cast
would pay twice in the forecast unless the current option's payment is counted exactly once. The chosen design must
give the menu and existing Force windows one chronological view of Force cards, pitch cards and mana sources, in both
the scorer and the real replay. Test two windows on one turn (cast Force at `AfterCast`, then the attacker/end-step
Force window), both payment modes, a countered Force, and two Remedies. Only then run the Anti-Lifegain paired A/B.

Concrete replay route to implement: make `owner_ops` the chronological payment ledger for **both** generic-menu actions
and the older Force windows. When `CastFov` commits, append one Force-cost operation at the current
`owner_ops_at = wave_ex.size()` position and retain `fov_cast` only as cast metadata for statistics and the trace.
`ApplyResponses` then pays solely through the interleaved operations and Wave exiles; its separate `fov_cast` payment
loop must go. `FovForecast` adds the candidate's Force-cost operation at its actual point in that same sequence,
including the combat candidate's later `fov_probe_wave_ex`. `BuildWindowMenu` already replays this sequence to form
the responder's owner-state copy. The older `FovPayable` must consult that paid copy and `LiveCanPay` against the
active board; its initial `fov` / `green` snapshots alone cannot tell which Force or pitch remains, and its single
`fov_mana_used` bit cannot represent a generic menu payment. Pass the surviving Force card number explicitly into
`CastFov`, rather than reading a stale `r.fov.back()`. Each cost operation must choose its pitch from the owner state
*at that operation*, so a countered Force still consumes its resources and a later window sees them gone. Keep the
generic Force option's explicit pitch variants distinct in the menu; the older Force windows' searched pitch choice
can continue through `FovPitch` at replay time. The split's persistent `Y.resp` carries these operations locally, so
the in-process and split scorers must replay the same ledger; test both transports before landing.

**What to do first for the biggest impact:**
* **Continue M1; S0 is landed.** M1 needs no engine change, and its items are among the highest-ranked gaps:
  Cyclone's EOT cycling, EE's Wave at beginning of combat against Emrakul / Kalonian, EE's Force at AfterCast against
  Aria, Unexpectedly Absent against Calming Verse, Skyclave via Vial. They are measurable deck by deck. S0 sizes S1-S2
  with real counts, so the cost section stops being a projection.
* **Then S1 -> S2.** They are the foundation for every structural row: abilities, triggers, upkeep, counter wars and
  stacking.
* **S7 waits for the USER (Q1).** It is the single largest item and the only one whose cost could change the suite's
  economics.

---

## 5. Open questions for the USER

Each one is a design fork that no recorded rule settles. Work proceeds on the stated default until answered.

**Q1. Response-aware planning (play-around, section 3.6 level 3): build it?**
* It is what makes EE hold {1} against an untapped Hexcatcher, makes Mill keep Counterspell mana, and makes every deck
  bait before it commits.
* The cost is a new branching factor inside every TurnSolver cast node (folded when the sampled opponent has no legal
  response). It lives in both executor and rollout, takes about 4-6 weeks, and the CPU effect is unknown until measured.
* The alternative stops at levels 1-2: a response-blind plan with real exchanges and re-planning. That is cheaper, but no
  deck ever plays around anything.
* **Recommendation:** build S0-S4 first, then S7 as a measured play change, reported with its per-deck A/B and CPU cost
  before adoption. Default while unanswered: S7 is not started; S0-S4 and M1-M2 proceed.

**Q2. The viewer's priority stops for the human.**
* Asking at every priority point where the human has a legal action is faithful, but could mean many prompts per turn.
* **Recommendation:** MTGO-style stops in the viewer.
  * Default ON: when the opponent puts an object on the stack, at the opponent's declare attackers / blockers, at the
    opponent's end step, and at the human's own upkeep.
  * Default OFF: every other step.
  * A "hold priority" modifier on the human's own casts.
  * An auto-pass whenever the human has no legal action.

  The engine's play is identical either way: an auto-passed point is the human's pass.
* Default while unanswered: this recommendation, built in S5.

**Q3. The non-active side's triggers during the active turn (G8): a whitelist or the general route?**
* The general route asks the other side after every event batch what it triggered (one round trip per batch in the
  split), so every trigger of Y's goes on X's stack at the right time.
* The whitelist covers only the trigger kinds that change mid-turn play, and leaves the rest resolving after the turn
  as today:
  * dies / leaves triggers that deal damage or create blockers;
  * tap triggers (Deeproot Pilgrimage);
  * ward;
  * "whenever an opponent casts" (already E3).
* **Recommendation:** the whitelist first (S6, M-sized), measured. Go general only if the census shows whitelist misses
  that matter.
* Default while unanswered: the whitelist.

**Q4. Should the active side's own-object fold (3.2) stay a fold, or should "respond to my own spell / trigger" always be
offered at the active side's priority?**
* The fold is sound for every gauntlet card except those the providers name explicitly: Cyclone's cycling, own-trigger
  pumps, evoke + Fling shapes.
* Offering it everywhere doubles the active side's points for almost no gain, but it is closer to "everything findable".
* **Recommendation:** keep the fold, with the named exceptions, and a unit per exception. A provider that adds a card
  with such an interaction must add its exception (the analyze-deck coverage check can flag `cards.json` cards whose
  oracle text responds to its own controller's objects).
* Default while unanswered: the fold.

Not questions (decided by standing rules, recorded so nobody re-asks them):
* Pass is always offered.
* Completeness at unlimited budget, with depth waves at a finite budget.
* No lever: every package is a play change, validated and accepted.
* The NC information sets and K samples follow the USER's 12-11 rulings.
* The EE defensive lines belong to the EE-defence agent.
* The K count stays *"not a question yet"* until the nck A/B is analysed.
