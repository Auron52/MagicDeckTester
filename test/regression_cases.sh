# Shared test matrix for the regression tester. Sourced by regression.sh for both
# running (compare against ground truth) and --accept (promote results to ground
# truth), so the matrix has a single source of truth. Data only -- no execution.
#
# A case is five whitespace-separated fields:  deck depth seed games budget
#   deck    key into DECK_FILE/DECK_PROF below
#   depth   lookahead depth (0 = heuristic only, no search)
#   seed    base RNG seed (disjoint across modes on purpose)
#   games   number of games
#   budget  per-decision virtual-ms search budget (ignored at depth 0)
# Lookahead bottoming is derived from depth by the engine (ON iff depth>0); no flag.
#
# Time budgets (shared across ALL decks; trim cheaper decks when adding new ones):
#   smoke      < 15 min   regression < 45 min   overnight full sweep (host-dependent)
# See test/TIMINGS.md for the measured per-case costs these counts are sized from.

# Per-deck folder layout (docs/design/per-deck-folder-layout.md): each deck's decklist,
# profile, and sibling models live in decks/<name>/. The engine resolves sibling artifacts
# (value/eval/constraints/keepmodel.exhaustive) directory-relative off the profile path.
declare -A DECK_FILE=(
  # fungus: the RETIRING INCUMBENT (v1), archived 2026-10-16 when the screen's winner was adopted as
  # the top-level list. The key still names the decklist it has always named -- ONE KEY PER DECKLIST
  # (see the case-key rule below and docs/design/kitty-v3-promotion-2026-10-14.md): repointing this
  # key at the NEW list would have silently diffed a different deck against v1's ground truth, which
  # is the +2.2620 repoint. It stays until the new list's own artifacts are generated and validated,
  # then it is removed with its GT keys.
  # fungusv3: THE SHIPPED LIST (adopted 2026-10-16). 39-round screen, ~1.06M games; beats the
  # candidate-b base by -0.4697 std / -0.5817 2hg on four disjoint seed blocks. The retiring
  # incumbent (v1) and the losing candidate (candidate-b) are ARCHIVED, not mapped: their rows and
  # GT keys come out with this change, per the kitty v3 promotion precedent. Both decklists remain
  # at decks/Fungus/v1-sporesower-shelldweller/ and decks/Fungus/candidate-b-2026-09/ with their
  # own fitted artifacts, so either can be restored to the suite as its own key if ever needed.
  [fungusv3]=decks/Fungus/Fungus.cod
  [slivers]=decks/Slivers/Slivers.txt
  [burn]=decks/Burn/Burn.txt
  [cmcburn]="decks/CMC Burn/CMC Burn.cod"
  [midrangeburn]="decks/Midrange Burn/Midrange Burn.cod"
  [onedropburn]="decks/1 Drop Burn/1 Drop Burn.cod"
  [modernrwburn]="decks/Modern RW Burn/Modern RW Burn.cod"
  [creatureburn]="decks/Creature Burn/Creature Burn.cod"
  [creaturelessburn]="decks/Creatureless Burn/Creatureless Burn.cod"
  [merfolk]=decks/Merfolk/Merfolk.cod
  [merfolkturns]="decks/Merfolk Turns/Merfolk Turns.cod"
  [th]="decks/Treasure Hunt/Treasure Hunt.txt"
  [knights]=decks/Knights/Knights.cod
  [whiteknights]="decks/White Knights/White Knights.cod"
  [kithkin]=decks/Kithkin/Kithkin.cod
  [antilife]=decks/Anti-Lifegain/Anti-Lifegain.cod
  [hinata]=decks/Hinata/Hinata.cod
  [beasts]=decks/Beasts/Beasts.cod
  [cyclone]="decks/Unpredictable Cyclone/Unpredictable Cyclone.cod"
  [shadowborn]="decks/Shadowborn Apostle/Shadowborn Apostle.cod"
  [dragonstorm]=decks/Dragonstorm/Dragonstorm.cod
  [auras]=decks/Auras/Auras.cod
  [modernauras]="decks/Modern Auras/Modern Auras.cod"
  [goblins]=decks/Goblins/Goblins.cod
  [creature_giving]="decks/Creature Giving/Creature Giving.cod"
  [mirrorwing]="decks/Mirrorwing Dragon/Mirrorwing Dragon.cod"
  [fivecolour]="decks/Five Colour/Five Colour.cod"
  [stompy]="decks/Stompy Surprise/Stompy Surprise.cod"
  [jumbo]="decks/Jumbo Cactuar/Jumbo Cactuar.cod"
  [minotaur]=decks/Minotaur/Minotaur.cod
  # kittyv3 IS the shipped KittyEquipment list (promoted 2026-10-14). The KEY keeps its `v3`
  # suffix on purpose: it was measured on this decklist and ONE KEY PER DECKLIST means a key never
  # moves to a different list. Renaming it to `kitty` would have had to reuse the names v1's GT
  # already occupies -- exactly the repoint that made a stale baseline read as +2.2620. v1 and v2
  # are archived with NO suite rows, per the mirrorwing/angels/critter convention.
  [kittyv3]="decks/Kitty Equipment/Kitty Equipment.cod"
  [dragons]=decks/Dragons/Dragons.cod
  [firebreathing]=decks/Firebreathing/Firebreathing.cod
  [cipher]=decks/Cipher/Cipher.cod
  [panglacial]="decks/Panglacial Ramp/Panglacial Ramp.cod"
  [shrines]=decks/Shrines/Shrines.cod
  [breaching]="decks/Breaching Dragonstorm/Breaching Dragonstorm.cod"
  [critter]="decks/Critter Lifegain/Critter Lifegain.cod"
  [lhc]="decks/Lifegain Heliod Combo/Lifegain Heliod Combo.cod"
  [clerics]=decks/Clerics/Clerics.cod
  [melira]="decks/Melira Pod/Melira Pod.cod"
  [angels]=decks/Angels/Angels.cod
  [fluctuator]=decks/Fluctuator/Fluctuator.cod
  [snow]=decks/Snow/Snow.cod
  [giants]=decks/Giants/Giants.cod
  [pirates]=decks/Pirates/Pirates.cod
  # selesnyav2: the USER-approved NEW SelesnyaLifegain list (2026-10-22 screen, arm FINAL_hh), generated in
  # its versioned folder v2-bogbeast-heroes/ BEFORE promotion (the kitty v3 route) and PROMOTED to the
  # top-level shipped path 2026-10-22. Its OWN key -- ONE KEY PER DECKLIST: it keeps the v2 suffix (as
  # kittyv3 did). The original list (key `selesnya`, archived as v1-avatar-alchemist) LEFT the suite 2026-10-22
  # (USER, once the v1-vs-current summary was approved); its references are still replayed on that list.
  [selesnyav2]="decks/Selesnya Lifegain/Selesnya Lifegain.cod"
  [soldiers]=decks/Soldiers/Soldiers.cod
  [pd]="decks/Prevent Damage/Prevent Damage.cod"
  [bruna]=decks/Bruna/Bruna.cod
  [landfall]=decks/Landfall/Landfall.cod
  [galadriel]=decks/Galadriel/Galadriel.cod
  [niv]=decks/NivMizzetCombo/NivMizzetCombo.cod
  [gods]=decks/Gods/Gods.cod
  [colossus]="decks/Colossus Hammer/Colossus Hammer.cod"
  [edf]="decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.cod"
  [vampires]=decks/Vampires/Vampires.cod
  [alchemist]="decks/Accomplished Alchemist/Accomplished Alchemist.cod"
  [elementals]="decks/Landfall Elementals/Landfall Elementals.cod"
  [extraturns]="decks/Extra Turns/Extra Turns.cod"
  [hydras]=decks/Hydras/Hydras.cod
  [martyr]="decks/Martyr Lifegain/Martyr Lifegain.cod"
  [redelem]="decks/Red Elementals/Red Elementals.cod"
  [morph]=decks/Morph/Morph.cod
  [flicker]=decks/Flicker/Flicker.cod
  [spirits]=decks/Spirits/Spirits.cod
  [mill]=decks/Mill/Mill.cod
  [boars]=decks/Boars/Boars.cod
  [sea]="decks/Sea Creatures/Sea Creatures.cod"
  [mazesend]="decks/Maze's End/Maze's End.cod"
  [worldfire]=decks/Worldfire/Worldfire.cod
  [keepmana]="decks/Keep Mana/Keep Mana.cod"
  [donate]=decks/Donate/Donate.cod
  [buyback]=decks/Buyback/Buyback.cod
  [coinflip]="decks/Coin Flip/Coin Flip.cod"
  [cantrips]=decks/Cantrips/Cantrips.cod
  [wildpair]="decks/Wild Pair/Wild Pair.cod"
  [curses]=decks/Curses/Curses.cod
  [elves]=decks/Elves/Elves.cod
  [wwelves]="decks/Wellwisher Elves/Wellwisher Elves.cod"
  [storagelands]="decks/Storage Lands/Storage Lands.cod"
  [stuffy]="decks/Stuffy Doll/Stuffy Doll.cod"
  [zombies]=decks/Zombies/Zombies.cod
  [treefolk]=decks/Treefolk/Treefolk.cod
  [walls]=decks/Walls/Walls.cod
  [blackdrain]="decks/Black Drain/Black Drain.cod"
  [shades]=decks/Shades/Shades.cod
  [greenstompy]="decks/Green Stompy/Green Stompy.cod"
  [recursion]=decks/Recursion/Recursion.cod
  [grozoth]=decks/Grozoth/Grozoth.cod
  [laststand]="decks/Last Stand/Last Stand.cod"
)
declare -A DECK_PROF=(
  [fungusv3]=decks/Fungus/Fungus.profile.json
  [slivers]=decks/Slivers/Slivers.profile.json
  [burn]=decks/Burn/Burn.profile.json
  [cmcburn]="decks/CMC Burn/CMC Burn.profile.json"
  [midrangeburn]="decks/Midrange Burn/Midrange Burn.profile.json"
  [onedropburn]="decks/1 Drop Burn/1 Drop Burn.profile.json"
  [modernrwburn]="decks/Modern RW Burn/Modern RW Burn.profile.json"
  [creatureburn]="decks/Creature Burn/Creature Burn.profile.json"
  [creaturelessburn]="decks/Creatureless Burn/Creatureless Burn.profile.json"
  [merfolk]=decks/Merfolk/Merfolk.profile.json
  [merfolkturns]="decks/Merfolk Turns/Merfolk Turns.profile.json"
  [th]="decks/Treasure Hunt/Treasure Hunt.profile.json"
  [knights]=decks/Knights/Knights.profile.json
  [whiteknights]="decks/White Knights/White Knights.profile.json"
  [kithkin]=decks/Kithkin/Kithkin.profile.json
  [antilife]=decks/Anti-Lifegain/Anti-Lifegain.profile.json
  [hinata]=decks/Hinata/Hinata.profile.json
  [beasts]=decks/Beasts/Beasts.profile.json
  [cyclone]="decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json"
  [shadowborn]="decks/Shadowborn Apostle/Shadowborn Apostle.profile.json"
  [dragonstorm]=decks/Dragonstorm/Dragonstorm.profile.json
  [auras]=decks/Auras/Auras.profile.json
  [modernauras]="decks/Modern Auras/Modern Auras.profile.json"
  [goblins]=decks/Goblins/Goblins.profile.json
  [creature_giving]="decks/Creature Giving/Creature Giving.profile.json"
  [mirrorwing]="decks/Mirrorwing Dragon/Mirrorwing Dragon.profile.json"
  [fivecolour]="decks/Five Colour/Five Colour.profile.json"
  [stompy]="decks/Stompy Surprise/Stompy Surprise.profile.json"
  [jumbo]="decks/Jumbo Cactuar/Jumbo Cactuar.profile.json"
  [minotaur]=decks/Minotaur/Minotaur.profile.json
  [kittyv3]="decks/Kitty Equipment/Kitty Equipment.profile.json"
  [dragons]=decks/Dragons/Dragons.profile.json
  [firebreathing]=decks/Firebreathing/Firebreathing.profile.json
  [cipher]=decks/Cipher/Cipher.profile.json
  [panglacial]="decks/Panglacial Ramp/Panglacial Ramp.profile.json"
  [shrines]=decks/Shrines/Shrines.profile.json
  [breaching]="decks/Breaching Dragonstorm/Breaching Dragonstorm.profile.json"
  [critter]="decks/Critter Lifegain/Critter Lifegain.profile.json"
  [lhc]="decks/Lifegain Heliod Combo/Lifegain Heliod Combo.profile.json"
  [clerics]=decks/Clerics/Clerics.profile.json
  [melira]="decks/Melira Pod/Melira Pod.profile.json"
  [angels]=decks/Angels/Angels.profile.json
  [fluctuator]=decks/Fluctuator/Fluctuator.profile.json
  [snow]=decks/Snow/Snow.profile.json
  [giants]=decks/Giants/Giants.profile.json
  [pirates]=decks/Pirates/Pirates.profile.json
  [selesnyav2]="decks/Selesnya Lifegain/Selesnya Lifegain.profile.json"
  [soldiers]=decks/Soldiers/Soldiers.profile.json
  [pd]="decks/Prevent Damage/Prevent Damage.profile.json"
  [bruna]=decks/Bruna/Bruna.profile.json
  [landfall]=decks/Landfall/Landfall.profile.json
  [galadriel]=decks/Galadriel/Galadriel.profile.json
  [niv]=decks/NivMizzetCombo/NivMizzetCombo.profile.json
  [gods]=decks/Gods/Gods.profile.json
  [colossus]="decks/Colossus Hammer/Colossus Hammer.profile.json"
  [edf]="decks/Eldrazi Displacer Flicker/Eldrazi Displacer Flicker.profile.json"
  [vampires]=decks/Vampires/Vampires.profile.json
  [alchemist]="decks/Accomplished Alchemist/Accomplished Alchemist.profile.json"
  [elementals]="decks/Landfall Elementals/Landfall Elementals.profile.json"
  [extraturns]="decks/Extra Turns/Extra Turns.profile.json"
  [hydras]=decks/Hydras/Hydras.profile.json
  [martyr]="decks/Martyr Lifegain/Martyr Lifegain.profile.json"
  [redelem]="decks/Red Elementals/Red Elementals.profile.json"
  [morph]=decks/Morph/Morph.profile.json
  [flicker]=decks/Flicker/Flicker.profile.json
  [spirits]=decks/Spirits/Spirits.profile.json
  [mill]=decks/Mill/Mill.profile.json
  [boars]=decks/Boars/Boars.profile.json
  [sea]="decks/Sea Creatures/Sea Creatures.profile.json"
  [mazesend]="decks/Maze's End/Maze's End.profile.json"
  [worldfire]=decks/Worldfire/Worldfire.profile.json
  [keepmana]="decks/Keep Mana/Keep Mana.profile.json"
  [donate]=decks/Donate/Donate.profile.json
  [buyback]=decks/Buyback/Buyback.profile.json
  [coinflip]="decks/Coin Flip/Coin Flip.profile.json"
  [cantrips]=decks/Cantrips/Cantrips.profile.json
  [wildpair]="decks/Wild Pair/Wild Pair.profile.json"
  [curses]=decks/Curses/Curses.profile.json
  [elves]=decks/Elves/Elves.profile.json
  [wwelves]="decks/Wellwisher Elves/Wellwisher Elves.profile.json"
  [storagelands]="decks/Storage Lands/Storage Lands.profile.json"
  [stuffy]="decks/Stuffy Doll/Stuffy Doll.profile.json"
  [zombies]=decks/Zombies/Zombies.profile.json
  [treefolk]=decks/Treefolk/Treefolk.profile.json
  [walls]=decks/Walls/Walls.profile.json
  [blackdrain]="decks/Black Drain/Black Drain.profile.json"
  [shades]=decks/Shades/Shades.profile.json
  [greenstompy]="decks/Green Stompy/Green Stompy.profile.json"
  [recursion]=decks/Recursion/Recursion.profile.json
  [grozoth]=decks/Grozoth/Grozoth.profile.json
  [laststand]="decks/Last Stand/Last Stand.profile.json"
)

# PLAY-SETTING SHAPE (USER 2026-10-27: "I would cut d3 b10 games to run more at play settings. d3 b10 is a nice
# sanity-check, but of much lower importance than what we ship."; play settings are "the numbers I'm more interested
# in for both quality and performance"). In every tier, each deck keeps ONE small d3 b10 sanity row (about a third of
# one former d3 row) and its play rows absorbed the freed core time, capped at the games they replaced and never
# below their former count. A searched row with depth 5 is the PLAY row: regression.sh drops its depth so the
# deck's value_play block picks it (d4/d5/d6/d7 per deck), and its budget is the deck's SHIPPED value_play
# budget_ms (b20 without an enabled block; Hinata b30, Goblins b60, Melira b60, Kitty b14). The overnight tier's
# former generous budgets (d3 b20/b80, play-depth b40/b80) became the shipped ones. 2HG rows that were d3-only
# became play rows on the same seed. FLOOR (USER 2026-10-27, "If the numbers of games are still less than Hinata we
# might need to upgrade them" -- "for decks that have mulligan profile and maybe the value-leaf. The low numbers are for
# decks that are in progress"): a deck WITH A KEEP TABLE has no play row with fewer games than Hinata's play rows in
# the same tier (hinata2hg's for a 2HG row). An in-progress deck keeps its small ENTRY set until its keep table. regression.sh WARNs when a play row's budget differs from the deck's shipped
# budget (a re-tuned play setting must re-tune these rows). The per-deck sizing comments below predate this
# reshape: their game counts and budgets are historical.

# Seeds: smoke=1001; regression=2002,3003 plus the continued tails of selected
# smoke rows (seed=1001+game_index); overnight=4004,5005,6006,7007.
# 2026-11-10 full rebaseline: play-row budgets follow the enabled deck sidecars;
# keep-table rows for Extra Turns, Cyclone and Merfolk meet the Hinata game floor.
# (counts sized from measured timings -- see test/TIMINGS.md)

# smoke: single-seed fast gate -- d0 full + small d3/d5 (deep-search crash check).
# At NODES_PER_VIRTUAL_MS=900 (rebased 90->900, 2026-06-20) the GATE modes run every deck at
# d3=10/d5=20 = 9000/18000 units = the old NPV=90 budget-100/200 level => BYTE-IDENTICAL to the
# pre-rebase GT (only antilife is new). The search is converged here, so a bigger gate budget
# buys ~nothing and is non-monotonic (th budget 40 turned game s3003/gi104 from a turn-5 win
# into turn 11 -- legal but volatile), and slivers actively spins on its heavy tail. The
# deeper/generous budgets live in OVERNIGHT instead. See search-perf-investigation memory.
SMOKE_CASES=(
  # Modern Auras: pre-artifact entry shape at shipped d5/b20. The 2HG canary checks the
  # 30-life combat clock. Admission still requires the same-run Hinata cost gate.
  "modernauras    0 1001 1000  0"
  "modernauras    3 1001   10 10"
  "modernauras    5 1001   40 20"
  "modernauras2hg 5 1001   20 20"
  # Zombies: pre-keep-table entry set. Gray Merchant drains each opponent, so 2HG has its own canary.
  "zombies    0 1001 1000  0"
  "zombies    3 1001   50 10"
  "zombies    5 1001  100 20"
  "zombies2hg 5 1001   25 20"
  # mazesend (Maze's End): ADDED 2026-11-18 by the analysis (docs/design/analysis-Maze's End.md, "S4"), all three
  # tiers at once, at Hinata's pre-keep-table ENTRY shape. Gates alternate-win ramp (Maze's End + ten Gate names),
  # MazesEndProvider, no value_play block -> play rows are d5 b20. No keep table and no value leaf yet, so GT WILL
  # move when they land. mazesend2hg is the small searched 2HG canary: no card reads heads or starting life
  # (Burgeoning's passive-opponent land play is one per opponent turn; Gates Ablaze is never cast).
  # P5 (USER 2026-11-18: "No point in playing d3 if we can test play settings instead at a cheaper price."): most d3
  # b10 games moved to d5 b20 play-setting games at about equal tier cost (S4 units/game: d3 b10 184K, d5 b20 230K
  # in smoke, 145K / 255K in regression), a small d3 sanity row kept in every tier. Same in REGRESSION/OVERNIGHT.
  "mazesend     0 1001 1000 0"
  "mazesend     3 1001   10 10"
  "mazesend     5 1001   40 20"
  # P5-2 (coordinator default, the same USER principle): the 2HG canary plays d5 b20 play-setting games instead of d3
  # b10, at about equal cost (measured on the P5 tree, 50 games seed 1001: d3 b10 76.7K units/game, d5 b20 130.5K;
  # 50 x 76.7K = 3.83M = 29 d5 games -> 30). GT NOT accepted (the coordinator's next shared accept).
  "mazesend2hg  5 1001   30 20"
  # worldfire (Worldfire): ADDED 2026-11-21 by the analysis (docs/design/analysis-Worldfire.md), all three tiers
  # at once, pre-keep-table ENTRY set, P5 shape (d5 b20 play rows, one small d3 b10 sanity row). WorldfireProvider,
  # no value_play block -> play rows are d5 b20. No keep table / value leaf yet, so GT WILL move when they land.
  # worldfire2hg: small searched 2HG canary -- Worldfire sets the TEAM life to 1 and exiles the second head's hand.
  "worldfire    0 1001 1000 0"
  "worldfire    3 1001   10 10"
  "worldfire    5 1001   40 20"
  "worldfire2hg 5 1001   20 20"
  # keepmana (Keep Mana): ADDED 2026-12-06 by the analysis (docs/design/analysis-Keep Mana.md; rows drafted
  # 2026-12-03, admitted once the cost gate passed at 1.99x Hinata), all three tiers at once, pre-keep-table ENTRY
  # set, P5 shape (d5 b20 play rows, one small d3 b10 sanity row). KeepManaProvider, no value_play block -> play
  # rows are d5 b20. No keep table / value leaf yet, so GT WILL move when they land.
  # keepmana2hg: small searched 2HG canary -- the Emrakul extra-turn loop must deal 30 team life instead of 20.
  "keepmana     0 1001 1000 0"
  "keepmana     3 1001   10 10"
  "keepmana     5 1001   40 20"
  "keepmana2hg  5 1001   20 20"
  # Donate: pre-artifact ENTRY set at d5 b20. With the two-pair Dig cap,
  # the corrected-source pooled PGO regression cost is 2.30x Hinata at its
  # worst searched shape. The 2HG smoke row checks the Illusions donation
  # line against a 30-life opposing team.
  "donate       0 1001 1000 0"
  "donate       3 1001   10 10"
  "donate       5 1001   40 20"
  "donate2hg    5 1001   20 20"
  # buyback (Buyback, Simic Sprout Swarm buyback): ADDED 2026-12-15 by the suite-entry agent (docs/design/analysis-Buyback.md,
  # "Regression suite entry"), all three tiers at once, pre-artifact ENTRY set, P5 shape (d5 b20 play rows, one small
  # d3 b10 sanity row). BuybackProvider, no value_play block -> play rows are d5 b20. No keep table / value leaf yet,
  # so GT WILL move when they land. buyback2hg: the smoke-only searched 2HG canary (no card scales with opponents;
  # the Sprout Swarm token clock must deal 30 team life instead of 20).
  "buyback      0 1001 1000 0"
  "buyback      3 1001   10 10"
  "buyback      5 1001   40 20"
  "buyback2hg   5 1001   20 20"
  # coinflip (Coin Flip): DRAFTED 2026-12-09 for the same-run suite cost gate (docs/design/analysis-Coin Flip.md);
  # pre-keep-table ENTRY set, P5 shape (d5 b20 play rows, one small d3 b10 sanity row). CoinFlipProvider, no
  # value_play block -> play rows are d5 b20. No keep table / value leaf yet, so GT WILL move when they land.
  # coinflip2hg: small searched 2HG canary -- Braingeyser decks ONE head (the team loses), Tavern/Efreet unchanged.
  "coinflip     0 1001 1000 0"
  "coinflip     3 1001   10 10"
  "coinflip     5 1001   40 20"
  "coinflip2hg  5 1001   20 20"
  # cantrips (Cantrips, Izzet instant/sorcery cantrips + cast-trigger payoffs): ADDED 2026-12-26 at the Cantrips
  # landing (docs/design/analysis-Cantrips.md), all three tiers at once, pre-keep-table ENTRY set, P5 shape (d5 b20
  # play rows, one small d3 b10 sanity row). CantripsProvider, no value_play block -> play rows are d5 b20. No keep
  # table / value leaf yet, so GT WILL move when they land; pre-keep-table bottoming dominates its per-game cost.
  # cantrips2hg: small searched 2HG canary (Guttersnipe-style payoffs hit EACH opponent; 30 team life).
  "cantrips     0 1001 1000 0"
  "cantrips     3 1001   10 10"
  "cantrips     5 1001   40 20"
  "cantrips2hg  5 1001   20 20"
  # wildpair (Wild Pair, W/B/G Wild Pair power+toughness chains): ADDED 2026-12-28 at the Wild Pair landing
  # (docs/design/analysis-Wild Pair.md), all three tiers at once, pre-keep-table ENTRY set, P5 shape (d5 b20 play
  # rows, one small d3 b10 sanity row). WildPairProvider, no value_play block -> play rows are d5 b20. No keep table
  # / value leaf yet, so GT WILL move when they land. Bucket bottoming ships (MTG_WILDPAIR_BUCKET_BOTTOM).
  # Cost gate (probe 2026-12-28, build/scratch/wpcost): 0.113x Hinata ms at play settings (1,823 vs 16,128 ms/game).
  # wildpair2hg: small searched 2HG canary (30 team life, two heads).
  "wildpair     0 1001 1000 0"
  "wildpair     3 1001   10 10"
  "wildpair     5 1001   40 20"
  "wildpair2hg  5 1001   20 20"
  # curses (Curses, Jund enchant-player Curses + Jokulhaups / Wildfire): ADDED 2026-12-28 at the Curses landing
  # (docs/design/analysis-Curses.md), all three tiers at once, pre-keep-table ENTRY set, P5 shape (d5 b20 play rows,
  # one small d3 b10 sanity row). CursesProvider, no value_play block -> play rows are d5 b20. No keep table / value
  # leaf yet, so GT WILL move when they land; provisional authored buckets now bottom without trial games.
  # curses2hg: small searched 2HG canary (the Curses enchant ONE head; Misfortunes / Thirst / Bloodletting per head,
  # the 2HG wipe clock N = 5; 30 team life).
  "curses       0 1001 1000 0"
  "curses       3 1001   10 10"
  "curses       5 1001   40 20"
  "curses2hg    5 1001   20 20"
  # elves (Elves, mono-G): ADDED 2026-11-26 by the analysis (docs/design/analysis-Elves.md), all three tiers at
  # once, pre-keep-table ENTRY set, P5 shape (d5 b20 play rows, one small d3 b10 sanity row). ElvesProvider (derives
  # SelesnyaLifegainProvider), no value_play block -> play rows are d5 b20. No keep table / value leaf yet, so GT WILL
  # move when they land. elves2hg: small searched 2HG canary (Galadhrim Brigade squad / Wave lethal vs 30 team life).
  "elves        0 1001 1000 0"
  "elves        3 1001   10 10"
  "elves        5 1001   40 20"
  "elves2hg     5 1001   20 20"
  # wwelves (Wellwisher Elves, mono-G): ADDED 2026-12-06 by the analysis (docs/design/analysis-Wellwisher Elves.md),
  # all three tiers at once, pre-keep-table ENTRY set, the Elves P5 shape (d5 b20 play rows, one small d3 b10 sanity
  # row). WellwisherElvesProvider (shared ElvesBaseProvider), no value_play block -> play rows are d5 b20; the USER-
  # reviewed Elves cast order is ON for this list. No keep table / value leaf yet, so GT WILL move when they land.
  # wwelves2hg: small searched 2HG canary (Joraga Warcaller / Genesis Wave lethal vs 30 team life).
  "wwelves      0 1001 1000 0"
  "wwelves      3 1001   10 10"
  "wwelves      5 1001   40 20"
  "wwelves2hg   5 1001   20 20"
  # storagelands (Storage Lands, R/G): ADDED 2026-11-28 by the analysis (docs/design/analysis-Storage Lands.md), all
  # three tiers at once, pre-keep-table ENTRY set, P5 shape (d5 b20 play rows, one small d3 b10 sanity row).
  # StorageLandsProvider (empty DeckProvider derivation), no value_play block -> play rows are d5 b20. No keep table
  # / value leaf yet, so GT WILL move when they land. storagelands2hg: Crackle with Power / Fall of the Titans hit the
  # second head.
  "storagelands    0 1001 1000 0"
  "storagelands    3 1001   10 10"
  "storagelands    5 1001   40 30"
  "storagelands2hg 5 1001   20 30"
  # Mill: provisional entry rows for the same-run suite cost gate; resize after measurement.
  "mill 0 1001 100 0"
  "mill 3 1001   5 10"
  "mill 5 1001   5 20"
  "mill2hg 5 1001  5 20"
  # boars (Boars): ADDED 2026-11-13 by the analysis (docs/design/analysis-Boars.md), all three tiers at once, at
  # martyr/galadriel's pre-keep-table ENTRY shape. Gruul creature ramp, BoarsProvider. Exhaustive keep table
  # ADOPTED 2026-11-19 (GT accepted with it live, all three tiers); no value leaf (the sampled-gate ladder plays).
  # Play setting d6/b40 (USER 2026-11-20, "D6B40 seems okay for Boars.", Boars.value.json's enabled value_play
  # block), so the d5 play rows run b40 in every tier (they were b20 under the built-in d5/b20 default). boars2hg: Zhur-Taa Druid
  # and Herald of Ilharg deal damage to EACH opponent, so heads matter.
  "boars      0  1001 1000  0"
  "boars      3  1001   50 10"
  "boars      5  1001  100 40"
  "boars2hg   5  1001   25 40"
  # sea (Sea Creatures): ADDED 2026-11-17 by the analysis (docs/design/analysis-Sea Creatures.md), all three tiers at
  # once, at Boars' pre-keep-table ENTRY shape. Simic big-creature ramp (Sagas, Sin, Trench Gorger),
  # SeaCreaturesProvider, no value_play block -> play rows are d5 b20. No keep table and no value leaf yet, so GT
  # WILL move when they land. sea2hg: Kiora Bests the Sea God II taps EACH opponent's nonland permanents and III
  # steals from an opponent, so heads matter.
  "sea        0  1001 1000  0"
  "sea        3  1001   50 10"
  "sea        5  1001  100 20"
  "sea2hg     5  1001   25 20"
  # stuffy (Stuffy Doll): ADDED 2026-11-18 by the analysis (docs/design/analysis-Stuffy Doll.md), all three tiers at
  # once, at Sea Creatures' pre-keep-table ENTRY shape (similar per-game cost: d5 b20 ~5.0 s/game thread-wall in the
  # same-run cost probe vs Sea's 6.4). Boros damage-reflection combo, StuffyDollProvider, no value_play block -> play
  # rows are d5 b20. No keep table and no value leaf yet, so GT WILL move when they land. stuffy2hg: Mogg Maniac
  # (target_opponent), Spiteful Sliver (target_player) and Stuffy Doll (chosen_player) aim at one head of the shared
  # team life, Forbidden Orchard's Spirit goes to a target opponent, and 30 team life outlasts two reflectors under
  # one Blasphemous Act (26), so heads and starting life both matter.
  "stuffy     0  1001 1000  0"
  "stuffy     3  1001   50 10"
  "stuffy     5  1001  100 20"
  "stuffy2hg  5  1001   25 20"
  # Morph: ENTRY set (no keep table, no value leaf) at its built-in d5/b20 play setting, hydras sizing
  # (similar per-game cost). No card scales with opponents or reads starting life, so morph2hg is the
  # small searched 2HG canary every deck carries. docs/design/analysis-Morph.md.
  "morph      0  1001 1000  0"
  "morph      3  1001   50 10"
  "morph      5  1001  100 20"
  "morph2hg   5  1001   25 20"
  # Flicker: ENTRY set (no keep table, no value leaf) at its built-in d5/b20 play setting, morph sizing. Admitted
  # 2026-12-27 at 0.568x Hinata real units/game (0.410x ms; probe build/scratch/claude/flicker-s5/probe2, Flicker d5 b20
  # seeds 98001 x100 vs Hinata d5 b30 x60, same pooled 1-thread batch). FlickerProvider; free-turn lock (Acidic Slime /
  # Venser emblem strip the opponent's lands). flicker2hg is the small searched 2HG canary. docs/design/analysis-Flicker.md.
  "flicker    0  1001 1000  0"
  "flicker    3  1001   50 10"
  "flicker    5  1001  100 20"
  "flicker2hg 5  1001   25 20"
  # Hydras: ENTRY set (no keep table, no value leaf) at its built-in d5/b20 play setting, extraturns
  # sizing. No card scales with opponents or reads starting life, so hydras2hg is the small searched
  # 2HG canary every deck carries (30 team life lengthens the clock). analysis-hydras.md.
  "hydras     0  1001 1000  0"
  "hydras     3  1001   50 10"
  "hydras     5  1001  100 20"
  "hydras2hg  5  1001   25 20"
  # Extra Turns entry at its built-in d5/b20 play setting. Expropriate and
  # Eldrazi attacks warrant a 2HG row.
  "extraturns 0 1001 1000 0"
  "extraturns 3 1001   50 10"
  "extraturns 5 1001  100 20"
  "extraturns2hg 5 1001 25 20"
  # Gods: provisional pre-artifact entry set; the regression tier measures admission cost.
  "gods       0  1001 1000  0"
  "gods       3  1001   20 10"
  "gods       5  1001   10 20"
  "gods2hg    5  1001   10 20"
  # Merfolk: provisional pre-keep-table ENTRY set; cost gate decides admission.
  "merfolk     0 1001 1000 0"
  "merfolk     3 1001   50 10"
  "merfolk     5 1001  100 20"
  "merfolk2hg  3 1001   50 10"
  # Midrange Burn: pre-keep-table ENTRY sizing, using Hinata's conservative game counts.
  # Admission requires the same-run <=3x Hinata cost verdict and mode-budget fit.
  # Chandra's per-opponent damage makes 2HG a relevant play row, not just a canary.
  "midrangeburn     0 1001 1000 0"
  "midrangeburn     3 1001   50 10"
  "midrangeburn     5 1001  100 20"
  "midrangeburn2hg  5 1001   25 20"
  # 1 Drop Burn (onedropburn): ADDED 2026-11-17 by the analysis (docs/design/analysis-1 Drop Burn.md). Pre-keep-table
  # ENTRY sizing at the built-in d5/b20 play setting. 2HG is a play row: every burn spell, Vexing Devil's
  # "any opponent may" and spectacle read the 30-life team, so the race length changes with the format.
  "onedropburn      0 1001 1000 0"
  "onedropburn      3 1001   50 10"
  "onedropburn      5 1001  100 20"
  "onedropburn2hg   5 1001   25 20"
  # Modern RW Burn: baseline-profile ENTRY set. Boltwave scales with opposing heads.
  "modernrwburn     0 1001 1000 0"
  "modernrwburn     3 1001   50 10"
  "modernrwburn     5 1001  100 20"
  "modernrwburn2hg  5 1001   25 20"
  # Creature Burn (creatureburn): ADDED 2026-11-20 by the analysis (docs/design/analysis-Creature Burn.md).
  # Pre-keep-table ENTRY sizing at the built-in d5/b20 play setting (1 Drop Burn's shape). 2HG is a play row:
  # every burn spell and ping, Browbeat's "any player may" and Price of Progress read the 30-life team.
  "creatureburn     0 1001 1000 0"
  "creatureburn     3 1001   50 10"
  "creatureburn     5 1001  100 20"
  "creatureburn2hg  5 1001   25 20"
  # Creatureless Burn: provisional static-keep entry sizing; 2HG exercises team-life burn,
  # Flamebreak, Wheel, and the second opposing head before the cost gate decides admission.
  "creaturelessburn     0 1001 1000 0"
  "creaturelessburn     3 1001   50 10"
  "creaturelessburn     5 1001  100 20"
  "creaturelessburn2hg  5 1001   25 20"
  # fungus: Hinata's sizing, adopted wholesale rather than probed (user call 2026-09-20).
  # MEASURED 2026-09-22 before adopting: this deck is the suite's most expensive by a clear margin
  # -- 281.8s CPU here (2nd behind snow's 520.5s) and 1,331.1s in REGRESSION, where it is 1st at
  # 2.6x snow. Smoke makespan 71s -> 112s, regression 159s -> 318s; both well inside their 15 min /
  # 45 min budgets, which is why it goes in now and the cost is an optimization target rather than
  # a blocker (USER: "Fungus should be in the suite unless there is a performance blocker").
  # fungusv3 takes the retiring incumbent's FULL sizing, which is exactly what the fungusb note
  # below anticipated ("re-sizing upward is fair game once the list is adopted and the incumbent's
  # cases come out"). Net effect on every tier is a SAVING: two Fungus lists leave, one arrives.
  "fungusv3  0 1001 1000 0"
  "fungusv3   3  1001    50 10"
  "fungusv3   5  1001   175 20"
  # fungusv32hg: the searched d3 2HG canary every deck is supposed to have (regression-testing
  # skill, "2HG variant cases"), 50 games, SMOKE ONLY -- same shape as kittyv32hg_smoke_d3_s1001.
  # This archetype had NO 2HG coverage in ANY tier before today, which was a real hole rather than
  # a sizing choice: the list adoption reads std and 2HG as CO-EQUAL, and this deck's whole 2HG
  # edge runs through Beastmaster Ascension (4->2 costs +0.0214 std but +0.1321 2hg), so a change
  # that broke 2HG play here would have moved nothing the suite watches.
  "fungusv32hg 5  1001    50 20"
  # fungusb (adoption candidate): HALF the incumbent's searched counts, deliberately. The point of
  # these cases is a DIGEST that tracks this list's play through the multi-day mulligan generation --
  # a digest does that at any game count, while the per-game cost here is ~14x the incumbent's
  # (measured 4.0 s/game at d5/b20, 2026-10-01). Half-sized, candidate-b adds roughly 5 core-min to
  # smoke against a 15 min x 24 core budget. Sized to be cheap enough that carrying two variants of
  # the suite's most expensive deck is uncontroversial; re-sizing upward is fair game once the list
  # is adopted and the incumbent's cases come out.
  "slivers 0 1001 1000 0"
  "slivers    3  1001    75 10"
  "slivers    5  1001   325 20"
  "burn    0 1001 1000 0"
  "burn       3  1001   100 10"
  "burn       5  1001   450 30"
  "cmcburn 0 1001 1000 0"
  "cmcburn    3 1001   50 10"
  "cmcburn    5 1001  100 20"
  "th      0 1001 1000 0"
  "th         3  1001    50 10"
  "th         5  1001   175 40"
  "knights 0 1001 1000 0"
  "knights    3  1001    75 10"
  "knights    5  1001   325 20"
  # whiteknights: knights' sizing exactly -- same tribe, same speed class (kills ~T4.3). Measured
  # 2.3 ms/game at d0, 7.0 at d5 b20 and 48.9 at d3 b10, so this whole block is ~16 core-s. NOTE the
  # d3-vs-d5 inversion: d3 b10 is ~7x COSTLIER per game than d5 b20 here, because a starved budget at
  # shallow depth re-searches instead of committing (the same effect derive_mullgen_setting.py measured
  # as d3 b20 = 5.87x d5 b20). So the d3 row, not the d5 row, is this deck's expensive one -- size that
  # one first if the smoke budget ever needs trimming.
  "whiteknights 0 1001 1000 0"
  "whiteknights 3  1001    75 10"
  "whiteknights 5  1001   325 20"
  # Kithkin: provisional WhiteKnights-class sizing; remeasure at the pinned Hinata cost gate.
  "kithkin 0 1001 1000 0"
  "kithkin 3  1001    75 10"
  "kithkin 5  1001   325 30"
  "antilife 0 1001 1000 0"
  "antilife   3  1001    75 10"
  "antilife   5  1001   325 20"
  # hinata: d0 full + a small d3/d5 gate. The max-mana backtracker gate (commit 9229b25) cut its
  # combo search ~15x, so d3/d5 are now affordable in the fast gate (~0.59/1.25 s/game, tail-inclusive
  # -- no multi-minute blowups anymore). Counts match th's smoke sizing; the d5 job is the smoke long
  # pole at ~94 s single-thread (still well under the 15-min budget). Full deep coverage is OVERNIGHT.
  "hinata  0 1001 1000 0"
  "hinata     3  1001    50 10"
  "hinata     5  1001   100 30"
  # Beasts entry: baseline profile, searched at the admitted d3/b10 and d5/b20 shapes.
  "beasts 0 1001 1000 0"
  "beasts 3 1001   30 10"
  "beasts 5 1001   30 30"
  # Cyclone entry: cost-gated d3/b10 and d5/b20 policy, before its keep table and value leaf.
  "cyclone 0 1001 1000 0"
  "cyclone 3 1001   50 10"
  "cyclone 5 1001  100 20"
  "cyclone2hg 3 1001 25 10"
  # shadowborn: ADDED 2026-11-03 by the analysis (docs/design/analysis-Shadowborn Apostle.md), all three tiers at
  # once (the all-or-none rule), at the cyclone gate shape and the overnight ENTRY set. Mono-black Shadowborn
  # Apostle + Thrumming Stone ripple chains into the four Demons. No keep table / value leaf yet, so GT WILL move
  # when they land. 2HG canary: Jetmir / Demon attacks read the 2HG life total.
  "shadowborn 0 1001 1000 0"
  "shadowborn 3 1001   50 10"
  "shadowborn 5 1001  100 20"
  "shadowborn2hg 3 1001 50 10"
  # dragonstorm: cheap storm/combo deck (d0 ~0.24ms/game; d3 ~0.17 s/game, d5 ~0.28 s/game measured).
  # Small d3/d5 gate mirroring th/hinata; deeper coverage lives in regression/overnight.
  "dragonstorm 0 1001 1000 0"
  "dragonstorm 3  1001    50 10"
  "dragonstorm 5  1001   150 20"
  # auras: the cheapest deep-search deck in the suite (measured 2026-07-28, single-thread:
  # d3 b10 ~0.023 s/game, d5 b20 ~0.0086 s/game -- d5 is CHEAPER than d3 because its value_play
  # block routes d5 through the O(1) value leaf while the d0/d3 coverage cases bypass it via
  # ignore_play_profile). No heavy tail at any of the 7 suite seeds. That buys it burn-tier
  # counts rather than the smaller th/hinata/dragonstorm sizing: ~9 s added single-thread.
  "auras   0 1001 1000 0"
  "auras      3  1001   100 10"
  "auras      5  1001   450 20"
  # goblins: cheap fast aggro (wins ~turn 4-5, short games). d0 full + small d3/d5 gate,
  # sized like dragonstorm/th; deeper coverage lives in regression/overnight.
  "goblins 0 1001 1000 0"
  "goblins    3  1001    50 10"
  "goblins    5  1001   100 60"
  # creature_giving: gift-the-opponent drain (wins ~turn 4.8). Dragonstorm-class cost
  # (measured 2026-08-06 single-thread: d0 ~0.14 ms/game, d3 b10 ~0.23 s/game, d5 b20
  # ~0.48 s/game) -> th/dragonstorm smoke sizing (~70 s ST added). Covers engine paths no
  # other deck exercises: enter-watchers, stacking Wurm sweeps, DotH upkeep sac-tutor,
  # cumulative upkeep, tutor_land_to_battlefield.
  "creature_giving 0 1001 1000 0"
  "creature_giving 3  1001    50 10"
  "creature_giving 5  1001   150 30"
  # mirrorwing: Zada/Mirrorwing copy-magnet swarm (Tier-3 trick engine; wins ~T4.8). Switched
  # 2026-08-24 from the v1-twinflame-anger list to the SHIPPING list (tournament winner + Game
  # Trail mana base; the archived v1 lives on at decks/Mirrorwing Dragon/v1-twinflame-anger/).
  # Dropping Twinflame took most of the copy-token combinatorics with it: re-measured on the new
  # list single-thread, d3 b10 ~0.20 s/game and d5 b20 ~0.30 s/game -- 4-6x CHEAPER than the v1
  # list's 0.9/1.8, so this deck is no longer Hinata-class and the counts below now carry a lot of
  # headroom (deliberately left as-is; raising them is a separate, GT-moving decision). No
  # multi-minute tail at suite budgets -- the provider prunes + strive fold are what keep it
  # tractable, see analysis-Mirrorwing Dragon.md. th/hinata smoke sizing.
  "mirrorwing 0 1001 1000 0"
  "mirrorwing 3  1001    50 10"
  "mirrorwing 5  1001   125 20"
  # fivecolour: 5-colour midrange, the ONLY deck whose value_play block asks for depth 6 besides
  # burn -- so its d5 case (depth key dropped, block owns the depth) is the suite's coverage of the
  # d6 + escalation_cap 5 path adopted 2026-08-14. Costliest deck per game in the suite, measured
  # 2026-08-14 single-thread over 2800 games: d0 ~0.03 ms/game, d3 b10 ~1.19 s/game, d5(->d6) b20
  # ~1.89 s/game -- it took the same hinata/mirrorwing sizing (mirrorwing was 0.9/1.8 on the v1
  # list; since the 2026-08-24 decklist switch it is ~0.20/0.30, so fivecolour now stands alone).
  # Tail is mild: 2 games of 2800 over 30 s (worst 60.8 s), no multi-minute blowups. ~5 min ST added.
  "fivecolour 0 1001 1000 0"
  "fivecolour 3  1001    50 10"
  "fivecolour 5  1001   125 40"
  # stompy: StompySurprise elf ramp (wins ~T4.9; StompyProvider -- discard buckets + tutor
  # lethality gate). Dragonstorm-class cost (probed 2026-08-21 single-thread at gate budgets:
  # d0 ~0 ms/game, d3 b10 ~0.28 s/game, d5 b20 ~0.63 s/game; no heavy tail, worst game
  # budget-bound). th/dragonstorm smoke sizing (~90 s ST added). Covers engine paths no other
  # deck exercises: scaled elf mana + growth credit, Lodge untap burst, MDFC spell//land,
  # sac-cost tutor (Natural Order), Terastodon K projection, Call of the Wild reveal chain.
  "stompy  0 1001 1000 0"
  "stompy     3  1001    50 10"
  "stompy     5  1001   175 20"
  # jumbo: mono-green ramp into hasty Jumbo Cactuar; baseline profile, no keep table.
  # Initial counts follow the similarly timed Stompy ramp list; the pooled gate
  # and first tier runs determine final cost and variance.
  "jumbo  0 1001 1000 0"
  "jumbo  3 1001   50 10"
  "jumbo  5 1001  175 20"
  # minotaur: Rakdos Minotaur tribal aggro (wins ~T5.0 at searched depth; MinotaurProvider since
  # 2026-08-30 -- Generic plus the user-amended cleanup-discard bucket policy). Ships a value leaf
  # with trust at d5.
  # Probed single-thread 2026-08-23: d0 ~0.0002 s/game, d3 b10 ~0.39 s/game, d5 b20 ~0.63 s/game
  # -- between stompy and hinata. Counts mirror slivers/knights smoke sizing, giving two ~95 s
  # single-thread jobs that pool alongside the existing gate (smoke makespan was ~160 s).
  "minotaur 0 1001 1000 0"
  "minotaur   3  1001    75 10"
  "minotaur   5  1001   325 20"
  # kittyv3: KittyEquipment -- THE SHIPPED LIST since 2026-10-14 (Puresteel Paladin / Sram /
  # Colossus Hammer / Sigarda's Aid / Dwalin + 0-cost shields). Ships an adopted exhaustive keep
  # table (a9a17e64) and a value leaf. Wins ~T3.8 searched.
  #
  # IT REPLACED v1 ON MEASUREMENT, NOT PREFERENCE. v3 vs v2-puresteel-hammer, 100,000 games on
  # fresh seeds (logs/kittyv3_integrate/v2_vs_v3.py), d5 b40 as the decision cell at the user's
  # direction ("the higher depth is the number that matters"): 48,000 games/arm, v2 3.8820 ->
  # v3 3.8265, delta -0.0555, 95% CI [-0.0705, -0.0405], t=-7.27 unpaired. The arms correlate at
  # +0.761 (56 of 60 main-deck cards shared, same seed bases), so the unpaired se is CONSERVATIVE;
  # clustering on the 32 cells gives t=-14.85. d7 b1000 as a direction check at the top of the
  # range agreed in sign at -0.0680. v3 is also 1.82x cheaper per game at d5 (719 vs 1312 ms) and
  # 2.11x at d7, with the unwon rate 1.44% -> 1.25%. The pre-registered bar was t <= -2.
  #
  # THE 2HG ROW MOVED WITH THE LIST. `kitty2hg` resolved to the v1 key (regression.sh:326 strips
  # the suffix: base=${deck%2hg}), so dropping v1 would have deleted the archetype's ONLY 2HG
  # coverage -- and std and 2hg are CO-EQUAL. It is now `kittyv32hg`, baselined fresh.
  #
  # ONE KEY PER DECKLIST is why this key keeps a `v3` suffix while being the shipped list. The
  # 2026-10-08 repoint of `kittyv2` to v3 is the lesson: GT's kittyv2 rows had been measured on
  # v2-puresteel-hammer, so from that day every rebaseline compared v3's play against v2's
  # baseline, and on 2026-10-11 it read as a +2.2620 aggregate "regression" on an equip change --
  # an engine bug that did not exist. A key whose meaning changes under a stable name cannot be
  # rebaselined, only re-derived. Renaming kittyv3 -> kitty here would have had to reuse the very
  # names v1's GT occupied, so the key stays and v1's rows were deleted outright.
  #
  # v1 (v1-kemba-balan: 2 Kemba + 2 Balan, 4 Kor Duelist, 22 Plains) and v2 (v2-puresteel-hammer)
  # are ARCHIVED with no suite rows, per the mirrorwing/angels/critter convention. Their
  # hand-played references are retained and still replayed -- test/viewer_protocol_check.py globs
  # references/** recursively and resolves a versioned folder to its versioned list, so an
  # archived list keeps its bench without carrying GT rows (user: "The only games we will continue
  # to play from the old lists should be the references. We'll hold on to those.").
  #
  # 3x RULE, measured 2026-10-11 under PGO: worst searched cell d5 b20 = 1,514 ms/game against the
  # 3,100 ms/game budget (3x fivecolour) => 0.49x, passing with more margin than v2 did (0.79x).
  "kittyv3 0 1001 1000 0"
  "kittyv3    3  1001    25 10"
  "kittyv3    5  1001   125 14"
  # dragons: mono-red Dragons ramp (Sol Ring/Dragonspeaker into 5-8 drops; wins ~T5.7-6.2, the
  # slowest clock in the suite after hinata). Same probe: d0 ~0.0004 s/game, d3 b10 ~0.98 s/game,
  # d5 b20 ~2.0 s/game -- 0.44x/0.52x minotaur. Defaults/static keep; ships a value leaf (no trust),
  # and DragonsProvider's cleanup-discard bucket policy.
  "dragons 0 1001 1000 0"
  "dragons    3  1001    75 10"
  "dragons    5  1001   325 20"
  # Firebreathing: mono-red Snow ramp, Braid upkeep mana, Comet Storm and
  # Phyrexian-mana dragons. Baseline/static keep; entry counts passed the pooled cost gate.
  "firebreathing 0 1001 1000 0"
  "firebreathing 3 1001   75 10"
  "firebreathing 5 1001  100 20"
  # Cipher: heavy searched deck without a keep table (~50 core-s/game), so Beasts-sized rows.
  "cipher 0 1001 1000 0"
  "cipher 3 1001   30 10"
  "cipher 5 1001   30 20"
  # Panglacial Ramp: the heaviest entry so far (~150 core-s/game until its keep table exists: 80-90% is mulligan
  # bottoming), so half of Cipher's and Beasts' counts.
  "panglacial 0 1001 1000 0"
  "panglacial 3 1001   12 10"
  "panglacial 5 1001   12 20"
  # Shrines: ADDED 2026-12-28 (docs/design/analysis-Shrines.md), all three tiers, pre-keep-table ENTRY set in Panglacial Ramp's shape:
  # trying out mulligan bottoms is most of its cost until a bucket bottom or a keep table exists, so few games.
  "shrines 0 1001 1000 0"
  "shrines 3 1001   12 10"
  "shrines 5 1001   12 20"
  # breaching: BreachingDragonstorm -- Temur cascade/free-cast combo (double sac-land burst into
  # Wanderer/Creative Technique chains; wins ~T3.5, 62% T3 at converged budgets). Pooled-probe
  # 2026-09-03 vs dragonstorm as in-batch anchor: d0 ~0.007 ms/game, d3 b10 ~0.38 s/game,
  # d5 b20 ~0.56 s/game (~7x/14x dragonstorm) -- kitty-class cost. Generic provider, no keep
  # model / value leaf yet (Stage 4 pending): the d5 cell will move when a value leaf is adopted
  # (its case omits depth so value_play owns it -- expected churn, regenerate GT then).
  "breaching 0 1001 1000 0"
  "breaching  3  1001    50 10"
  "breaching  5  1001   175 20"
  # critter: CritterLifegain -- mono-white lifegain aggro (Soul Warden shell into Ajani's Pridemate /
  # Voice of the Blessed / Archangel of Thune / Heliod; wins ~T5). Probed single-thread 2026-09-08 at
  # the gate budgets: d3 b10 ~0.20 s/game, d5 b20 ~0.43 s/game -- breaching-class cost, so it takes
  # breaching's shape. CritterLifegainProvider (Generic + walker-aware legend keep); no keep model /
  # value leaf yet (the d5 cell will move when a value leaf is adopted -- regenerate GT then).
  "critter 0 1001 1000 0"
  "critter    3  1001    50 10"
  "critter    5  1001   175 80"
  # lhc: LifegainHeliodCombo -- ADDED 2026-10-27 (analysis-Lifegain Heliod Combo.md). The CritterLifegain
  # shell plus the Heliod + Walking Ballista loop, Martyr of Sands, Abiding Grace, Emeria. Own provider
  # (LifegainHeliodComboProvider, derived from CritterLifegainProvider). No keep table / value leaf yet:
  # critter's shape (similar per-game cost), overnight on the ENTRY set. Play rows = d5 b20 (no value_play).
  "lhc 0 1001 1000 0"
  "lhc        3  1001    50 10"
  "lhc        5  1001   175 20"
  # clerics: Clerics -- ADDED 2026-12-02 (analysis-Clerics.md). Mono-white Cleric lifegain (Soul Warden shell,
  # Ancestor's Prophet, Westvale Abbey, Well of Lost Dreams, Heliod). Own provider (ClericsProvider, DeckProvider
  # base). No keep table / value leaf yet: lhc's ENTRY shape. Play rows = d5 b20 (no value_play).
  # Play rows re-tuned b20 -> b30 on 2026-12-04 with the USER's d6/b30 play setting (Clerics.value.json,
  # "staged_d6b30 sounds better"); every clerics/clerics2hg d5 row in every tier follows it.
  "clerics 0 1001 1000 0"
  "clerics    3  1001    50 10"
  "clerics    5  1001   175 30"
  # melira: RESTORED 2026-09-08 (user: "performance should be close to other decks"). Dropped
  # 2026-09-06 at smoke d3 31 s/game, d5 26 s/game (72% of the tier's core-time from one deck).
  # The wall was the 1-ply search LEAF re-running the greedy subset walk at every rollout turn
  # (93% of a d3 game, unprunable: 99.5% of visited subsets survive every feasibility filter);
  # the deck now ships `search_leaf_depth: 0` in its profile (quality-neutral on 3000/2000
  # paired games) plus byte-identical walk/tutor opts. Measured 2026-09-08 in 1000-game batches:
  # d3 0.65-0.78 s/game, d5 1.2 s/game -- third-costliest deck, under fivecolour (1.27 / 1.93)
  # and fluctuator (1.67 / 3.10). Full record: docs/design/analysis-Melira Pod.md SESSION 2026-09-08.
  "melira 0 1001 1000 0"
  "melira     3  1001    25 10"
  "melira     5  1001    100 120"
  # angels: ADDED 2026-09-18 (mono-white Angels tribal; analysis-Angels.md). Full kitty/critter
  # shape because it is one of the CHEAPEST decks in the matrix -- measured single-threaded at the
  # tier's own budgets: d0 ~0 s, d3 b10 0.066 s/game, d5 b20 0.060 s/game (cf. dragons 0.98 / 2.00).
  # Smoke's share is ~26 core-s. THAT PREDICTION CAME TRUE AND IS SPENT: the note here used to say
  # the deck shipped the leafless single-pass shape (leaf: none) and that the d3/d5 cells would move
  # if a value leaf were ever adopted. One was, on 2026-09-19 with the v2 decklist (598848fa /
  # 4e81a3e7), and all 20 keys were rebaselined then. Angels now ships a regenerated value sidecar
  # (0.32x the leafless cost) plus an exhaustive keep model; note its value_play block carries only
  # expected_buckets/mull_gen_*, so enabled stays false and the d5 rows run the ENGINE default depth
  # rather than a block-locked one -- the sidecar's mere PRESENCE is what activates the hybrid leaf.
  # Added specifically to close a hole the ledger documents: with no GT key, NOTHING in the repo
  # noticed when an engine change moved this deck's play, and its claude-play sweep record could go
  # stale silently. That had to be checked by hand once already (2026-09-18, digests, Saga work).
  "angels 0 1001 1000 0"
  "angels     3  1001    75 10"
  "angels     5  1001   325 20"
  # 2HG gate (user request 2026-09-04): "<deck>2hg" = the SAME deck/profile at starting_life 30
  # + opponent_heads 2 (regression.sh strips the suffix for file lookup and adds the job fields).
  # Small on purpose -- just enough that a change which obviously ignores 2HG (second-face
  # targeting, "each opponent" x heads) moves a committed digest. Searched d3 cases for the decks
  # with 2HG-RELEVANT cards: hinata (Crackle both heads / Soulfire second flip), antilife
  # (Cutter/Silence "each other player" + partner gift, Aria/Grove x2), minotaur (Fanatic
  # devotion x2), goblins (Chainwhirler ping x2), knights (Adeline token per head), fivecolour
  # (Deathrite drain x2), fluctuator (Drannith Stinger's "whenever you cycle another card,
  # deals 1 damage to EACH OPPONENT" -- 2 per cycle under two heads, so the kill needs ~15 cycles
  # against 30 team life instead of 20 against 20), and angels -- which qualifies on a DIFFERENT
  # AXIS and is the reason this block was extended on 2026-09-20. Angels is the ONLY deck in the
  # repo carrying a `life_above_start_anthem_*` card (Righteous Valkyrie, and it plays FOUR), so
  # the conditional-anthem pass in SpellEffects.h (~3216-3246) -- read by every combat, board-eval
  # and SBA site through ComputeLordBonus -- had NO 2HG coverage anywhere. That pass compares life
  # against gamesetup::StartingLife() + 7, i.e. 27 at std but 37 at 2HG; a regression to the
  # literal 27 is INVISIBLE at std and catastrophic at 2HG, where starting life is already 30 and
  # the anthem would switch on at turn 0 with zero lifegain, permanently, for the whole team.
  # VERIFIED BY INJECTION, not assumed (2026-09-20): hardcoding the two compares in
  # SpellEffects.h to 20 + N moved angels2hg_smoke_d3_s1001 from 5.1900/46e221cf95fafbe2 to
  # 5.1000/e1fbb67860ed2f9a (the always-on anthem is worth ~0.09 turns) while leaving
  # angels_smoke_d3_s1001 BYTE-IDENTICAL at 4.6680/4df60477ed79b23d. Reverting restored both.
  # So this row is the only thing in the repo that fails on that bug. Not heads-scaling: the deck has no "each opponent"
  # effect the engine models (Lightstall Inquisitor's ETB is disclosed structurally inert), so this
  # case is bought entirely by the starting-life axis. Every OTHER deck gets a small SEARCHED canary -- d3 at 50 games (user,
  # 2026-09-04: d0 "isn't all that useful"; fewer games at search depth instead) -- so a
  # heads-plumbing break in the search/rollout path moves a committed digest too.
  "hinata2hg  5  1001    25 30"
  "beasts2hg 5  1001    10 30"
  "antilife2hg 5  1001   100 20"
  "minotaur2hg 5  1001   100 20"
  "goblins2hg 5  1001    75 60"
  "knights2hg 5  1001    75 20"
  # whiteknights2hg: treated as a RELEVANT deck, not a canary, and the evidence is direct. Its firing
  # harness shows Hero of Bladehold's attack_tokens_per_opponent gate is observable ONLY at 2 heads
  # (49/200 games differ there, 0/400 at one head) -- it is arithmetically inert at 1 head, so a normal
  # case structurally cannot see it. The deck also runs Adeline, whose token clause IS per-opponent, so
  # both sides of the "each opponent x heads" class sit in one deck. ~4 core-s.
  "whiteknights2hg 5  1001    75 20"
  "fivecolour2hg 5  1001    25 40"
  "fluctuator2hg 5  1001    75 40"
  # angels2hg: antilife/minotaur sizing. Angels is one of the cheapest decks in the matrix
  # (d3 b10 ~0.066 s/game), so the whole relevant-tier treatment costs ~7 core-s here.
  "angels2hg  5  1001   100 20"
  "slivers2hg 5  1001    50 20"
  "burn2hg    5  1001    50 30"
  "cmcburn2hg 5 1001 25 20"
  "th2hg      5  1001    50 40"
  "dragonstorm2hg 5  1001    50 20"
  "auras2hg   5  1001    50 20"
  "creature_giving2hg 5  1001    50 30"
  "mirrorwing2hg 5  1001    50 20"
  "stompy2hg  5  1001    50 20"
  "kittyv32hg 5  1001    50 14"
  "dragons2hg 5  1001    50 20"
  "firebreathing2hg 5 1001 25 20"
  "cipher2hg 5 1001 10 20"
  "panglacial2hg 5 1001 5 20"
  "shrines2hg 5 1001 5 20"
  "breaching2hg 5  1001    50 20"
  "critter2hg 5  1001    50 80"
  "lhc2hg     5  1001    50 20"
  "clerics2hg 5  1001    50 30"
  "melira2hg  5  1001    25 120"
  "pirates2hg 5  1001    50 20"
  "soldiers2hg 5  1001    50 30"
  # colossus2hg: a canary for Speaker of the Heavens' "at least 7 life more than your STARTING life
  # total" gate, which reads the 2HG starting life (30), and for a 30-life opponent the Hammer must reach.
  "colossus2hg 5  1001    50 20"
  # elementals2hg: a small searched canary (no per-opponent card in the list).
  "elementals2hg 5  1001    25 20"
  # redelem2hg: a small searched canary. No card in the list reads heads or opponents: no "each opponent" effect,
  # no attack_tokens_per_opponent, no life-total gate (Sunspine Lynx's ETB hits "each player" per NONBASIC land,
  # inert vs the land-less goldfish; Lightning Bolt is "any target"). Only the 30-life clock moves.
  "redelem2hg 5  1001    25 30"
  # pd2hg: a RELEVANT deck, not a canary -- Dina ("each opponent loses 1"), Rolling Earthquake /
  # Pyrohemia ("each player") and Vito ("target opponent") all read heads / life. See the pd rows.
  "pd2hg      5  1001    25 20"
  # fluctuator: free-cycling combo (Fluctuator makes every cycler {0}; Drannith Stinger turns each
  # cycle into a ping). Measured single-thread at the GATE budgets 2026-09-05: d0 0.0001 s/game,
  # d3 b10 1.34 s/game, d5 b20 2.81 s/game, with NO game over 30 s at any of them -- the heavy tail
  # this deck shows at b200 is budget-driven, not structural, so the gate sizing is safe. th/hinata
  # counts => ~7 core-min added to the pooled batch.
  "fluctuator 0 1001 1000 0"
  "fluctuator 3  1001    50 10"
  "fluctuator 5  1001   175 40"
  # giants: mono-red Giant tribal (Stinkdrinker cost reduction into Inferno Titan / Surtland
  # Flinger fling / Tectonic Giant modal). Measured single-thread at the GATE budgets 2026-09-22,
  # post-rebase: d0 1000 games in 2 ms (free), d3 b10 0.521 s/game, d5 b20 1.098 s/game, and NO
  # game over 30 s across 1400 games -- no heavy tail. th/hinata counts => ~2.7 core-min added.
  # Cost note: the deck carries TWO searched axes of its own (MTG_FLING_AXIS, MTG_TECTONIC_AXIS)
  # plus a tutor decline arm; measured at these budgets the two axes are +9% wall at d3 / +26% at
  # d5 and buy -0.060 / -0.067 turns, so the sizing above already includes them.
  "giants 0 1001 1000 0"
  "giants     3  1001    50 10"
  "giants     5  1001   150 20"
  # pirates: U/R Aether Vial Pirates tribal (Buccaneer reveal-or-pay, Mimic/Automaton chosen type,
  # Corsair/Larcenist Treasures, Forerunner tutor-to-top drains). Added 2026-09-26 with Giants' sizing;
  # cost measured in the tier -- see the note beside the regression rows.
  "pirates 0 1001 1000 0"
  "pirates    3  1001    50 10"
  "pirates    5  1001   175 20"
  # selesnyav2: the NEW list ("decks/Selesnya Lifegain/," promoted from v2-bogbeast-heroes 2026-10-22: 18 Elves,
  # 4 Bogbeast, 2 Heroes' Reunion, 2 Genesis Wave; Alchemist / Wellwisher / Verdant Sun's Avatar / Sanctuary
  # out). ENTERED at the original list's gate shape (pirates' counts) and the overnight ENTRY set; no keep table and no
  # value leaf yet, so GT WILL move when they land (the overnight rows expand to the FULL set just before the
  # keep table is adopted; both landed 2026-10-22, bc8766e76). selesnyav22hg: the screen measured std and 2HG as CO-EQUAL formats for this list,
  # so it carries the vampires entry shape for 2HG (smoke d3, regression d3+d5, overnight d5) rather than a
  # smoke-only canary. Nothing in the 60 reads opponent heads, but Feed the Clan / Heroes' Reunion are
  # "target player" gains, and a second head lengthens the race the deck is ranked on.
  "selesnyav2 0 1001 1000 0"
  "selesnyav2 3  1001    50 10"
  "selesnyav2 5  1001   175 20"
  "selesnyav22hg 5  1001    50 20"
  # soldiers: W/x Human Soldier tribal on Aether Vial (Champion / Thalia's Lieutenant counters, Field
  # Marshal / Kudro / Coppercoat / Darien / Rick lords, Harbin's 5-attacker pump, Beachhead's team
  # pump, Thalia's symmetric noncreature tax). ADDED 2026-10-04 (analysis-Soldiers.md) at PIRATES'
  # counts. Measured on an idle 24-core box at seed 777000, 600 games/cell: d3 b10 0.57 s/game,
  # d5 b20 1.04 s/game, d5 b40 1.49 s/game, no game over 30 s -- pirates' class, so the same counts.
  # 2HG: smoke canary only (soldiers2hg below) -- nothing in the 60 reads opponent heads or starting
  # life; Brutal Cathar exiles an opponent creature (immaterial to damage) and Esper Sentinel's
  # opponent-cast trigger is inert.
  "soldiers 0 1001 1000 0"
  "soldiers   3  1001    50 10"
  "soldiers   5  1001   175 30"
  # pd (Prevent Damage): Tamanoa / Rhox Faithmender turn Manabarbs, Spellshock, painland and sweeper
  # self-damage into lifegain; Vito / Dina turn the lifegain into the drain. Tutors (Beseech, Living
  # Wish into a 15-card sideboard, Green Sun's Zenith) make it the widest searched menu in the repo.
  # ADDED 2026-10-08 (analysis-Prevent Damage.md, "Suite admission"): kept OUT of all three tiers
  # until it fit the 3x rule (USER 2026-09-28). Measured 2026-10-08 in ONE pooled batch with every
  # searched regression case of every both-artifact deck (PGO binary, 20 threads, an externally
  # loaded box -- every deck ran ~2x its cached cost, so only the RATIO is quoted): worst PD case d5
  # b20 s3003 3,092 ms/game vs hinata 2,328 (the batch's costliest both-artifact deck) = 1.33x,
  # fivecolour 1,690 = 1.83x. Per-game ~2.5 s d3 b10 / ~3.1 s d5 b20 in that batch, so the counts
  # are the ledger's P9 shape (small d5 counts: a 30 s SLOW-GAME at d3 is possible). Pre value leaf
  # and pre keep table: clairvoyant bottoming is ~45% of its search units, so GT WILL move when the
  # artifacts land.
  "pd 0 1001 1000 0"
  "pd         3  1001    25 10"
  "pd         5  1001    100 20"
  # bruna: RESTORED TO ALL THREE TIERS 2026-10-09 (USER: "see if Bruna earns a spot back in the suite").
  # It was removed 2026-10-06 (USER: "Yes, we should take Bruna out.") for failing the 3x suite-cost rule
  # (~3.9 s/game after the Glittering Wish sideboard widened from 4 to 11 names). The Wish / Open the
  # Armory candidate rules (0111b1b5) brought it back inside: ONE pooled regression-tier batch on a QUIET
  # box (load ~0) measured its worst searched case, d5 b20 s3003, at 4,683 ms/game against hinata's
  # 1,812 (the costliest deck with both artifacts) -> 2.58x, budget 5,437 (suite_gate --measure-all).
  # Value leaf ADOPTED 2026-10-10 (6a8fd686, GT re-accepted in all three tiers); no keep table yet, so GT
  # WILL move when it lands. Cost in the tiers (2026-10-09, before the value leaf; Bruna
  # rows alone): overnight makespan 27m46s on 24 cores with 285 games over 30 s; ~70% of its search is
  # the clairvoyant mulligan-bottoming playouts the keep table replaces (analysis-Bruna.md, slow games).
  "bruna2hg   5  1001    50 20"
  "bruna 0 1001 1000 0"
  "bruna      3  1001    50 10"
  "bruna      5  1001   150 20"
  # edf (EldraziDisplacerFlicker): ADDED 2026-10-17. suite_gate --cost on ONE pooled regression-tier run
  # (Release, quiet box) measured its worst searched case, d5 b20 s3003, at 6,174 ms/game against pd's
  # 2,695 (the costliest deck with both artifacts) -> 2.29x, budget 8,086. Sized like pd (closest per-game
  # cost): at Bruna's counts it was 26% of the regression tier. No value leaf / keep table yet, so GT WILL
  # move when they land; overnight carries the ENTRY set.
  "edf2hg     5  1001    25 20"
  "edf 0 1001 1000 0"
  "edf        3  1001    25 10"
  "edf        5  1001    100 20"
  # snow: ADDED 2026-09-20, at the USER's ask, and the sizing is the whole design question -- this
  # is one of the most expensive decks in the repo per game and its cost is strongly SEED-dependent
  # (measured d3 b10: 0.89 s/game at seed 1001 but 2.17-2.49 at the regression seeds; d5 b20:
  # 1.91 at 1001, 1.78-4.38 elsewhere). So the counts are sized per TIER off the tier's own seeds,
  # not off one measurement, and the d0 row is free (1000 games in 13 ms).
  #
  # THE BINDING CONSTRAINT IS THE SINGLE SLOWEST GAME, not the mean: a pooled batch's makespan
  # cannot go below its longest game, and Snow has d5 games up to 98 s at other seeds. At seed 1001
  # these exact counts were measured with ZERO games over the 30 s SLOW-GAME threshold, which is
  # why the smoke tier can afford full-sized rows where the overnight tier gets the tail instead.
  #
  # SIZE OFF A PROBE THAT RUNS WHAT THE SUITE RUNS. A standalone `--batch` probe priced these rows
  # at 89/96 core-s; in the tier they cost 185/195, because regression.sh passes
  # --lookahead-bottoming at every searched depth and the probe did not. Play is identical either
  # way (same avg, same digest) -- the 2x is bottoming-lookahead work alone. MEASURED IN THE TIER:
  # ~380 core-s added, smoke makespan 32s -> 46s. Budget is 15 min, so this is ~5% of it.
  #
  # WHY IT IS WORTH IT: Snow is the deck that ships breakpoint condemnation, and a condemnation
  # interaction silently deleted 54% of its value-leaf labels for four days (cd00879e) with nothing
  # to go red, precisely because Snow had no suite coverage. This closes that hole.
  "snow 0 1001 1000 0"
  "snow       3  1001    25 10"
  "snow       5  1001   125 20"
  # landfall: ADDED 2026-10-16 on the USER's decision (docs/design/analysis-Landfall.md, L1), all three
  # tiers at once (the all-or-none rule). Before its artifacts it was 4.30x PD in one pooled run; with the
  # USER's fetch-rule prune it is ~3.1x at the first-proposed 50/25 rows and 2.64x at these (92-99% of the
  # cost is mulligan-bottoming trial games, which the keep table replaces). The USER chose "a slightly
  # smaller set until the keep table is done": counts are ~PD's admission shape
  # (d3 30/40, d5 15/20; overnight d3 4x250, d5 4x150). Grow them back at the keep-table adoption. Profile
  # ships `search_leaf_depth: 0` (the greedy horizon leaf). No value leaf and no keep table yet, so
  # GT WILL move when they land. No 2HG row: the deck has no "each opponent" effect or
  # starting-life-relative card for a second head to scale.
  "landfall 0 1001 1000 0"
  "landfall   3  1001    25 10"
  "landfall   5  1001    100 20"
  # galadriel: ADDED 2026-10-17 (docs/design/analysis-Galadriel.md) at Landfall's pre-keep-table admission
  # shape; RESIZED 2026-10-18 after the keep table + value leaf landed (USER: "we should resize all of the
  # regression test rows for the deck") -- smoke/regression to the Selesnya/Bruna shape, overnight to the
  # FULL standard set (d3 4x1000 b20, d5 4x500 b40; 2hg ~1/3 at d5 b40): with the keep table + leaf its
  # worst searched case measured ~170 ms/game (was 2,969 before the keep table). 2HG rows:
  # Crackle with Power hits "up to X targets", so a second head is a second Crackle target.
  "galadriel 0 1001 1000 0"
  "galadriel  3  1001    50 10"
  "galadriel  5  1001   175 20"
  "galadriel2hg 5  1001    75 20"
  # niv: ADDED 2026-10-18 (docs/design/analysis-NivMizzetCombo.md), all three tiers at once, at Landfall's /
  # Galadriel's pre-keep-table admission shape (d3 30/40, d5 15/20; overnight d3 4x250, d5 4x150) -- grow
  # at the keep-table adoption. No value leaf and no keep table yet, so GT WILL move when they land. 2HG
  # rows: Niv-Mizzet's "any target" ping is single-target (x1 whatever the heads), so a 30-life team
  # needs a longer draw/ping loop -- and Tandem Lookout's draws are MANDATORY.
  "niv 0 1001 1000 0"
  "niv        3  1001    25 10"
  "niv        5  1001    100 20"
  "niv2hg     5  1001    25 20"
  # colossus: ADDED 2026-10-17 by the analysis (docs/design/analysis-Colossus Hammer.md), all three tiers
  # at once (the all-or-none rule), at the pirates / soldiers gate shape and the overnight ENTRY set.
  # Colossus Hammer (+10/+10) on a double striker through five equip cheats; most games end T3-T5. No
  # value leaf and no keep table yet, so GT WILL move when they land. The USER's full cast order and the
  # Path exclusion are ON (2026-10-18, MTG_COLOSSUS_ORDER / MTG_COLOSSUS_NO_PATH); the AI-drafted discard
  # buckets ship OFF (MTG_COLOSSUS_BUCKET_DISCARD) pending the USER.
  "colossus 0 1001 1000 0"
  "colossus   3  1001    50 10"
  "colossus   5  1001   175 20"
  # vampires: ADDED 2026-10-18 by the analysis (docs/design/analysis-Vampires.md), all three tiers at
  # once (the all-or-none rule), at the colossus / pirates gate shape and the overnight ENTRY set. B/R/W
  # Vampire tribal on Aether Vial: madness (Falkenrath Gorger), discard / sacrifice outlets, Bloodghast
  # recursion, Drana's first-strike-step counters, Bloodline Keeper's transform. No value leaf and no
  # keep table yet, so GT WILL move when they land. vampires2hg: Bloodghast's haste (an opponent at <= 10
  # life), "an opponent lost life this turn" (Pit Fighter, Socialite) and Captivating Vampire's targets
  # all read the 2HG life total / heads.
  "vampires 0 1001 1000 0"
  "vampires   3  1001    50 10"
  "vampires   5  1001   175 20"
  "vampires2hg 5  1001    50 20"
  # alchemist: ADDED 2026-10-20 by the analysis (docs/design/analysis-Accomplished Alchemist.md), all three tiers
  # at once (the all-or-none rule), at the colossus gate shape and the overnight ENTRY set. Accomplished
  # Alchemist + an untapper is unbounded mana; the kill is Stroke of Genius at the opponent (deck-out) or a
  # wished Scholar. No keep table / value leaf yet, so GT WILL move when they land; the overnight ENTRY set
  # expands to the FULL set just before the keep table is adopted. 2HG canary: Scholar drains each opponent and
  # Stroke targets ONE head's library.
  "alchemist 0 1001 1000 0"
  "alchemist  3  1001    50 10"
  "alchemist  5  1001   150 20"
  "alchemist2hg 5  1001    25 20"
  # elementals (LandfallElementals): ADDED 2026-10-19 by the analysis (docs/design/analysis-Landfall Elementals.md),
  # all three tiers at once (the all-or-none rule), at the colossus gate shape and the overnight ENTRY set:
  # its worst searched case measured ~1.6 s/game (0.55x galadriel) before a keep table -- most of it
  # mulligan-bottoming trial games, which the keep table replaces; the overnight rows grow to the FULL set
  # at the keep-table adoption. Key `elementals`, not `landfall_elementals`, so no `landfall_` prefix match can capture it.
  # No value leaf and no keep table yet, so GT WILL move when they land.
  "elementals 0 1001 1000 0"
  "elementals 3  1001    50 10"
  "elementals 5  1001   125 20"
  # martyr (Martyr Lifegain): ADDED 2026-11-10 by the analysis (docs/design/analysis-Martyr Lifegain.md), all three
  # tiers at once (the all-or-none rule), at HINATA's row shape (its d5 b20 games cost ~1.75x Hinata's in search
  # units; the 3x gate measured 0.69x Hinata in ms on a contended 12-thread box) and the overnight ENTRY set. Mono-W Martyr of
  # Sands / Serra Ascendant lifegain with a Lurrus graveyard-recast loop and Umezawa's Jitte. No value leaf and no
  # keep table yet, so GT WILL move when they land. martyr2hg: Serra Ascendant's 30-life and Speaker of the
  # Heavens' "7 more than your starting life" both read the 2HG starting life (30).
  "martyr 0 1001 1000 0"
  "martyr     3  1001    50 10"
  "martyr     5  1001   100 20"
  "martyr2hg  5  1001    25 20"
  # redelem (Red Elementals): ADDED 2026-11-14 by the analysis (docs/design/analysis-Red Elementals.md, section
  # "Regression suite (4-bis/5j)"), all three tiers at once (the all-or-none rule), at martyr's (= Hinata's) row
  # shape and the overnight ENTRY set. Mono-R Elementals aggro: haste/sacrifice beaters (Spark, Ball Lightning,
  # Hellspark unearth, Firecat morph), Nova Chaser champion, Thunderkin attack-trigger reanimation, Incandescent
  # Soulstoke lord + put-from-hand (incl. the opponent-end-step window), Metallic Mimic. RedElementalsProvider.
  # No value_play block (play = d5 b20), no value leaf and no keep table yet, so GT WILL move when they land.
  "redelem 0 1001 1000 0"
  "redelem    3  1001    50 10"
  "redelem    5  1001   100 30"
  # Spirits: pre-keep-table ENTRY set on the Merfolk template (d5/b20 play setting, no value_play block).
  # spirits2hg is the small searched 2HG canary (no card scales with opponents or reads starting life).
  "spirits     0 1001 1000 0"
  "spirits     3 1001   50 10"
  "spirits     5 1001  100 20"
  "spirits2hg  3 1001   50 10"
  # Merfolk Turns: entered at a provisional pre-keep-table ENTRY set (d3 10, d5 30), sized from the Merfolk/
  # Spirits templates; raised 2026-11-20, just before its keep-table adoption, to the standard smoke shape (d3 50
  # b10, d5 100 b20 = Hinata's smoke play-row floor) and accepted with the table ABSENT first. The 2HG row is a
  # small 30-life searched canary.
  "merfolkturns 0 1001 1000 0"
  "merfolkturns 3 1001   50 10"
  "merfolkturns 5 1001  100 20"
  "merfolkturns2hg 3 1001 10 10"
  "treefolk 0 1001 1000 0"
  "treefolk 3 1001 50 10"
  "treefolk 5 1001 100 20"
  "treefolk2hg 3 1001 10 10"
  # walls (Walls): ADDED 2026-12-01 by the analysis (docs/design/analysis-Walls.md), all three tiers at once, at
  # the pre-keep-table ENTRY shape (Stuffy Doll's). Bant defenders dealing combat damage by toughness (Arcades,
  # Assault Formation), WallsProvider, no value_play block -> play rows are d5 b20. No keep table and no value
  # leaf yet, so GT WILL move when they land. walls2hg: Tree of Redemption exchanges YOUR life total with its
  # toughness, so 30 team life changes the Tree's line; 2HG starting life matters.
  "walls      0  1001 1000  0"
  "walls      3  1001   50 10"
  "walls      5  1001  100 20"
  "walls2hg   5  1001   25 20"
  # blackdrain (Black Drain): ADDED 2026-12-04 by the analysis (docs/design/analysis-Black Drain.md), all three tiers
  # at once, at the Walls / Zombies pre-keep-table ENTRY shape. BlackDrainProvider, no value_play block -> play rows
  # are d5 b20. No keep table and no value leaf yet, so GT WILL move when they land. blackdrain2hg: Gray Merchant
  # drains EACH opponent (x heads), Divinity of Pride's 25-life threshold is absolute (30 team life), and the
  # Exquisite Blood loop runs off the shared team pool.
  "blackdrain    0  1001 1000  0"
  "blackdrain    3  1001   50 10"
  "blackdrain    5  1001  100 20"
  "blackdrain2hg 5  1001   25 20"
  # shades (Shades): ADDED 2026-12-15 by the analysis (docs/design/analysis-Shades.md), all three tiers at once, at the
  # Black Drain pre-keep-table ENTRY shape. ShadesProvider, no value_play block -> play rows are d5 b20. No keep table
  # and no value leaf yet, so GT WILL move when they land. shades2hg: Exsanguinate and extort drain EACH opponent
  # (x heads against one shared 30 team life), so the doubled drain changes the kill turn.
  "shades        0  1001 1000  0"
  "shades        3  1001   50 10"
  "shades        5  1001  100 20"
  "shades2hg     5  1001   25 20"
  # greenstompy (Green Stompy): ADDED 2026-12-20 by the analysis (docs/design/analysis-Green Stompy.md), all three tiers
  # at once, at the Shades pre-keep-table ENTRY shape with the d5 block cut to 60 (~9 core-s per d5 b20 game, ~1.8x
  # Hinata). GreenStompyProvider, no value_play block -> play rows are d5 b20. No keep table and no value leaf yet, so GT
  # WILL move when they land. No 2HG rows: nothing in the deck scales with the number of opponents.
  "greenstompy   0  1001 1000  0"
  "greenstompy   3  1001   50 10"
  "greenstompy   5  1001   60 20"
  # recursion (Recursion, Rakdos graveyard recursion: Squee / Krovikan Horror / Master of Death + discard outlets):
  # ADDED 2026-12-28 by the analysis (docs/design/analysis-Recursion.md, I24), all three tiers at once.
  # suite_gate v6 --cost: PASS, 0.574x Hinata real WALL ms per game at play settings in the same batch (units 0.806x,
  # the --contended reading, is over the bar; see the ledger). RecursionProvider, no value_play block -> play rows are
  # d5 b20. No keep table yet: every mulligan plays its bottom trials as full games (~25-30 CPU-s per d5 b20 game, about
  # 3/4 of it bottoming), so the smoke d5 block is 25 games. No value leaf. GT WILL move when either lands. No 2HG rows.
  "recursion     0  1001 1000  0"
  "recursion     3  1001   50 10"
  "recursion     5  1001   25 20"
  # Grozoth enters at a small pre-keep-table shape: its full-game bottoming
  # trials dominate wall time. The paired 2 GiB cache gate is 0.519x Hinata
  # on real play; run the tier with MTG_PLAN_CACHE_KB=2097152 until the
  # default one-worker cache policy is made representative of the viewer.
  "grozoth       0  1001 1000  0"
  "grozoth       3  1001    2 10"
  # Preserve the five original play-depth games while splitting the heavy
  # index-4 tail into a separate schedulable case (<15 min per smoke job).
  "grozoth       5  1001    3 20"
  "grozoth       5  1004    2 20 3"
  "grozoth2hg    3  1001    2 10"
  # Last Stand: small pre-keep-table ENTRY set. Its d5 search passes the
  # 0.65x Hinata real-play gate with the provider's one-target search policy,
  # but mulligan bottom trials are full games and dominate total tier wall.
  "laststand     0  1001 1000  0"
  "laststand     3  1001    2 10"
  "laststand     5  1001    5 20"
)

# regression: ~8-9 min pre-commit sweep -- two seeds at d3/d5, d0 single seed.
# GATE budgets: every deck at d3=10/d5=20 (NPV=900) = old units => BYTE-IDENTICAL to the
# pre-rebase GT, FULL game counts kept. Converged + stable; the deeper budgets are in OVERNIGHT
# (see SMOKE block). slivers must stay low regardless -- it spins on its heavy tail (s2002 d5
# was 16.5 min at budget 200) for zero benefit. d0 has no search. Only antilife is new here.
REGRESSION_CASES=(
  "creaturelessburn 3 30002 3 0"
  "creaturelessburn 5 30002 3 0"
  # Modern Auras: pre-artifact entry shape; see the SMOKE block.
  "modernauras    0 2002 1000  0"
  "modernauras    3 2002   15 10"
  "modernauras    5 2002   60 20"
  "modernauras    5 3003   60 20"
  "modernauras2hg 5 2002   30 20"
  # Costly seed-1001 smoke tails. The sixth field is the original global game index;
  # seed = 1001 + that index, so --both still runs exactly the old game set.
  "mazesend      5 1041   92  20 40"
  "gods         3 1021   30  10 20"
  "gods         5 1011   40  20 10"
  "gods2hg      5 1011   15  20 10"
  "cyclone2hg   3 1026   25  10 25"
  "fivecolour2hg 5 1026  25  40 25"
  "alchemist2hg 5 1026  25  20 25"
  "zombies       3 30281    5  0"
  "zombies       5 30281    5  0"
  "zombies       0 2002 1000  0"
  "zombies       3 2002   50 10"
  "zombies       5 2002  150 20"
  "zombies       5 3003  150 20"
  "zombies2hg    5 2002   75 20"
  # mazesend: see the SMOKE block (2026-11-18, pre-keep-table ENTRY set).
  "mazesend     0 2002 1000 0"
  "mazesend     3 2002   15 10"
  "mazesend     5 2002  184 20"
  "mazesend     5 3003  150 20"
  # worldfire: see the SMOKE block (2026-11-21 entry set).
  "worldfire    0 2002 1000 0"
  "worldfire    3 2002   15 10"
  "worldfire    5 2002   60 20"
  "worldfire    5 3003   60 20"
  "worldfire2hg 5 2002   30 20"
  # keepmana: see the SMOKE block (2026-12-06 entry set).
  "keepmana     0 2002 1000 0"
  "keepmana     3 2002   15 10"
  "keepmana     5 2002   60 20"
  "keepmana     5 3003   60 20"
  "keepmana2hg  5 2002   30 20"
  "donate       0 2002 1000 0"
  "donate       3 2002   15 10"
  "donate       5 2002   60 20"
  "donate       5 3003   60 20"
  # buyback: ENTRY set (see the SMOKE block, 2026-12-15).
  "buyback      0 2002 1000 0"
  "buyback      3 2002   15 10"
  "buyback      5 2002   60 20"
  "buyback      5 3003   60 20"
  # coinflip: ENTRY set (see the SMOKE block).
  "coinflip     0 2002 1000 0"
  "coinflip     3 2002   15 10"
  "coinflip     5 2002   60 20"
  "coinflip     5 3003   60 20"
  "coinflip2hg  5 2002   30 20"
  # cantrips: ENTRY set (see the SMOKE block, 2026-12-26).
  "cantrips     0 2002 1000 0"
  "cantrips     3 2002   15 10"
  "cantrips     5 2002   60 20"
  "cantrips     5 3003   60 20"
  "cantrips2hg  5 2002   30 20"
  # wildpair: ENTRY set (see the SMOKE block, 2026-12-28).
  "wildpair     0 2002 1000 0"
  "wildpair     3 2002   15 10"
  "wildpair     5 2002   60 20"
  "wildpair     5 3003   60 20"
  "wildpair2hg  5 2002   30 20"
  # curses: ENTRY set (see the SMOKE block, 2026-12-28).
  "curses       0 2002 1000 0"
  "curses       3 2002   15 10"
  "curses       5 2002   60 20"
  "curses       5 3003   60 20"
  "curses2hg    5 2002   30 20"
  # elves: see the SMOKE block (2026-11-26 entry set).
  "elves        0 2002 1000 0"
  "elves        3 2002   15 10"
  "elves        5 2002   60 20"
  "elves        5 3003   60 20"
  "elves2hg     5 2002   30 20"
  # wwelves: see the SMOKE block (2026-12-06 entry set).
  "wwelves      0 2002 1000 0"
  "wwelves      3 2002   15 10"
  "wwelves      5 2002   60 20"
  "wwelves      5 3003   60 20"
  "wwelves2hg   5 2002   30 20"
  # storagelands: see the SMOKE block (2026-11-28 entry set).
  "storagelands    0 2002 1000 0"
  "storagelands    3 2002   15 10"
  "storagelands    5 2002   60 30"
  "storagelands    5 3003   60 30"
  "storagelands2hg 5 2002   30 30"
  # Elves unbudgeted backstop (2026-11-26): budget-0 play is CHEAP on this deck -- screened 28 blocks (30001..30541
  # step 20, 3 games each, d3+d5, abandon_units 2000000, MTG_SLOW_GAME_MS=5000, 32 workers): every game finished,
  # 0 SLOW-GAME, slowest 3-game job 4.9 s. 20-game confirmation: 30081 d3 4.9 s / d5 2.8 s here; 30381 (d3 6.2 s /
  # d5 4.5 s) in OVERNIGHT. 0 slow games in either.
  "elves        3 30081   20 0"
  "elves        5 30081   20 0"
  # Wellwisher Elves unbudgeted backstop (2026-12-06): budget-0 play is cheap on this deck -- screened 28 blocks
  # (30001..30541 step 20, 3 games each, d3+d5, abandon_units 2000000, MTG_SLOW_GAME_MS=5000, 2 lane workers beside
  # a 32-thread generation): every game finished; 6 SLOW-GAME (5.3-32 s, blocks 30101/30161/30181/30321). 20-game
  # confirmation of the five cheapest: 30061 d3 11.7 s / d5 10.7 s here (0 slow games); 30261 (d3 15.8 s / d5
  # 11.9 s, 0 slow) in OVERNIGHT. 30301 had a 31 s game at 20 games, so it was not used.
  "wwelves      3 30061   20 0"
  "wwelves      5 30061   20 0"
  # Worldfire unlimited backstop (2026-11-21): budget-0 play is DEGENERATE on this deck -- screened 28 blocks
  # (30001..30541 step 20, 3 games each, d3+d5, abandon_units 2000000, MTG_SLOW_GAME_MS=5000, 32 workers): most
  # games hit the 2M-unit cap (50-360 s each). Only 30401 and 30521 have a first game under 5 s at BOTH depths, so
  # each row is ONE game (the block's gi0): 30401 here, 30521 in OVERNIGHT.
  "worldfire    3 30401    1 0"
  "worldfire    5 30401    1 0"
  # Storage Lands unlimited backstop (2026-11-28): budget-0 play is DEGENERATE on this deck -- screened 28 blocks
  # (30001..30541 step 20, 3 games each, d3+d5, abandon_units 2000000, MTG_SLOW_GAME_MS=5000, 32 workers): 130
  # games of 168 over 5 s, 46 hit the 2M-unit cap. Only 30061 and 30301 have a first game under 5 s at BOTH depths, so each
  # row is ONE game (the block's gi0): 30061 here, 30301 in OVERNIGHT.
  "storagelands    3 30061    1 0"
  "storagelands    5 30061    1 0"
  # Keep Mana unlimited backstop (2026-12-06): budget-0 play is DEGENERATE on this deck -- screened 28 blocks
  # (30001..30541 step 20, 3 games each, d3+d5, abandon_units 2000000, MTG_SLOW_GAME_MS=5000, 6 workers on a shared
  # host): 118 of 168 games over 5 s, 6 d5 games hit the 2M-unit cap. Blocks whose first game is under 5 s at BOTH
  # depths: 30181, 30201, 30221, 30241, 30441; 30221 is the only one whose first TWO games are. So 30221 x2 here,
  # 30201 and 30181 (gi0 each) in OVERNIGHT.
  "keepmana     3 30221    2 0"
  "keepmana     5 30221    2 0"
  # Coin Flip unlimited backstop (2026-12-10): screened 28 blocks (30001..30541 step 20, 3 games each, d3+d5,
  # abandon_units 2000000, MTG_SLOW_GAME_MS=5000; 52 of 56 jobs finished, the 4 unfinished were the slowest): ~1/3
  # of blocks lose a game to the 2M-unit cap. All 3 games cheap at BOTH depths: 30001, 30041, 30101, 30341, 30381,
  # 30541 (re-screened with MTG_COIN_DUP_THUMB on: every game under 5 s). 30341 + 30001 here, 30381 + 30101 in OVERNIGHT.
  "coinflip     3 30341    3 0"
  "coinflip     5 30341    3 0"
  "coinflip     3 30001    3 0"
  "coinflip     5 30001    3 0"
  # Cantrips unlimited backstop (2026-12-26): budget-0 play is NEAR-DEGENERATE on this deck -- screened 28 blocks
  # (30001..30541 step 20, 3 games each, d3+d5, abandon_units 2000000; binary 65ec6a348): 165 of 168 games hit the
  # 2M-unit cap. Only three single games finish: d3 30501 gi1 (turn 4, 328k units, 17.5 s), d3 30541 gi0 (turn 5,
  # 349k units, 15.6 s) and d5 30541 gi0 (turn 5, 1.15M units, 50 s). So 30541 gi0 at both depths here, and 30501 gi1
  # (row seed 30502 + game_index column 1, matching the screen's seed and game index) at d3 in OVERNIGHT. No clean
  # d5 game exists for the overnight half. Screen: build/scratch/cantrips-land/bs-screen/ (primary checkout).
  "cantrips     3 30541    1 0"
  "cantrips     5 30541    1 0"
  # Wild Pair unlimited backstop (2026-12-28): screened 28 blocks (30001..30541 step 20, 3 games each, d3+d5,
  # abandon_units 2000000, MTG_SLOW_GAME_MS=5000; combined Cantrips-B/C + Wild Pair tree dba868f92): 23 of 28 blocks
  # finish every game at both depths; 5 blocks hit the cap (30041, 30121, 30341, 30401, 30541). 30301: d3 1.75 s /
  # 22k units, d5 1.46 s / 18k units for all 3 games. 30441 goes to OVERNIGHT. Screen: build/scratch/wpcost/bs/.
  "wildpair     3 30301    3 0"
  "wildpair     5 30301    3 0"
  # Maze's End unlimited backstop (2026-11-18): budget-0 play is DEGENERATE on this deck -- screened 28 blocks
  # (30001..30541 step 20; 10 games each for 30001..30181, 3 for the rest; d3+d5, abandon_units 2000000,
  # MTG_SLOW_GAME_MS=5000, 8 workers): 171 of 246 games hit the 2M-unit cap (12-110 s each). No block's first
  # two games finish at both depths, so each row is ONE game (a block's first game, the only shape whose seed and
  # game_index match the screen). 30121 gi0 under 5 s at both depths; 30081 gi0 d3 9.0 s / 1.10M units, d5 under
  # 5 s. Disjoint from the overnight blocks.
  "mazesend     3 30121    1 0"
  "mazesend     5 30121    1 0"
  "mazesend     3 30081    1 0"
  "mazesend     5 30081    1 0"
  # Mill: provisional entry rows for the same-run suite cost gate; resize after measurement.
  "mill 0 2002 100 0"
  "mill 3 2002   5 10"
  "mill 5 2002   5 20"
  "mill 5 3003   5 20"
  "mill2hg 5 2002 5 20"
  # boars: see the SMOKE block (2026-11-13 entry set; play rows b40 since the 2026-11-20 d6/b40 play setting).
  "boars      0  2002 1000  0"
  "boars      3  2002   50 10"
  "boars      5  2002  150 40"
  "boars      5  3003  150 40"
  "boars2hg   5  2002   75 40"
  # sea: see the SMOKE block (2026-11-17, pre-keep-table entry set).
  "sea        0  2002 1000  0"
  "sea        3  2002   50 10"
  "sea        5  2002  150 20"
  "sea        5  3003  150 20"
  "sea2hg     5  2002   75 20"
  # Boars unlimited backstop (2026-11-13): 5-game blocks screened at d3 and d5 (budget 0, abandon_units 2e6);
  # 30261..30265 finished every game at both depths, each under 15 s. The deck's d5 budget-0 tail is heavy
  # (~16% of screened d5 games hit the cap), so keep this block fixed. Disjoint from the overnight block.
  "boars            3 30261   5 0"
  "boars            5 30261   5 0"
  # Sea Creatures unlimited backstop (2026-11-17): 16 5-game blocks screened at d3 and d5 (budget 0, abandon_units
  # 2e6, 30001..30151 step 10); 30011 was the cheapest clean block (d5 18 s, slowest game 6.0 s; d3 6.4 s). The
  # deck's budget-0 tail is heavy (d5 blocks 16-263 s, one capped game at 30073), so keep this block fixed.
  # Disjoint from the overnight block (30051).
  "sea              3 30011   5 0"
  "sea              5 30011   5 0"
  # stuffy: ENTRY set, two d5/b20 play blocks + one d3/b10 sanity row (see the SMOKE block).
  "stuffy     0  2002 1000  0"
  "stuffy     3  2002   50 10"
  "stuffy     5  2002  150 20"
  "stuffy     5  3003  150 20"
  "stuffy2hg  5  2002   75 20"
  # Stuffy Doll unlimited backstop (2026-11-18): 16 5-game blocks screened at d3 and d5 (budget 0, abandon_units
  # 2e6, MTG_SLOW_GAME_MS=5000, 30001..30151 step 10). The deck's budget-0 tail is heavy: 6 of 160 games hit the
  # cap (d5 30041/30111/30121/30141 x2, d3 30111) and d5 blocks ran up to 453 s. 30071 was the cheapest clean block
  # (d3 2.1 s, d5 1.4 s for 5 games, no game over 5 s); keep it fixed. Disjoint from the overnight block (30091).
  "stuffy           3 30071   5 0"
  "stuffy           5 30071   5 0"
  # Morph: ENTRY set, two d5/b20 play blocks + one d3/b10 sanity row (see the SMOKE block).
  "morph      0  2002 1000  0"
  "morph      3  2002   75 10"
  "morph      5  2002  150 20"
  "morph      5  3003  150 20"
  "morph2hg   5  2002   75 20"
  # Morph unlimited backstop: screened 30001..30020 at d3 and d5 (abandon_units 2e6, MTG_SLOW_GAME_MS=5000).
  # The deck's budget-0 tail is heavy (30010/30011 hit the cap); 30001..30003 run under 1 s at both depths.
  "morph            3 30001   3 0"
  "morph            5 30001   3 0"
  # Flicker: ENTRY set, two d5/b20 play blocks + one d3/b10 sanity row (see the SMOKE block).
  "flicker    0  2002 1000  0"
  "flicker    3  2002   75 10"
  "flicker    5  2002  150 20"
  "flicker    5  3003  150 20"
  "flicker2hg 5  2002   75 20"
  # Flicker unlimited backstop (2026-12-27): 3-game blocks 30001..30071 screened at d3 and d5 (abandon_units 2e6,
  # 1 thread on a loaded box). The deck's budget-0 tail is heavy (d5: 30011/30021/30051 hit the cap, a 668 s game in
  # 30031; d3: 30011 hit it), mostly in no-keep-table mulligan bottom trials. Re-screened at its own base: d3 30001 x3
  # (max 20.7 s) and d5 30001 x1 (14.3 s; the block's gi1 was 62 s). Disjoint from the overnight block (30041).
  "flicker          3 30001   3 0"
  "flicker          5 30001   1 0"
  # Hydras: ENTRY set, two d5/b20 play blocks + one d3/b10 sanity row (see the SMOKE block).
  "hydras     0  2002 1000  0"
  "hydras     3  2002   75 10"
  "hydras     5  2002  150 20"
  "hydras     5  3003  150 20"
  "hydras2hg  5  2002   75 20"
  # Hydras unlimited backstop: screened 30001..30020 at d3 and d5 (abandon_units 2e6, MTG_SLOW_GAME_MS=5000).
  # 30013 hits the cap at d5 (18 s at d3); 30001..30005 are all under 5 s at both depths. Disjoint from overnight.
  "hydras           3 30001   5 0"
  "hydras           5 30001   5 0"
  # Extra Turns: two independent play blocks before the keep table.
  "extraturns 0 2002 1000 0"
  "extraturns 3 2002  75 10"
  "extraturns 5 2002 150 20"
  "extraturns 5 3003 150 20"
  "extraturns2hg 5 2002 75 20"
  # Cyclone unlimited backstop: originally screened 30031..30033 at d3 and d5.
  # Seed 30033 now reaches the 2e6-unit cap (the d5 GT has two completed games).
  # Keep this block fixed: a newly degenerate game is the regression signal.
  "cyclone          3 30031 3 0"
  "cyclone          5 30031 3 0"
  # Shadowborn unlimited backstop: screened 30071..30075 at d3 and d5 (abandon_units 2e6, MTG_SLOW_GAME_MS=5000);
  # 30072 hit the cap at d5, so the block is 30073..30075 (every game < 2e6 units, max ~4 s).
  "shadowborn       3 30073 3 0"
  "shadowborn       5 30073 3 0"
  # Midrange Burn screened backstop: 30021..30023, with
  # abandon_units=2000000 and MTG_SLOW_GAME_MS=5000; preserve screened blocks thereafter.
  # Screen: build/midrange-burn-analysis/backstop-screen.log; max game 10.2 s.
  # regression.sh applies the 2e6-unit cap automatically.
  "midrangeburn     3 30021 3 0"
  "midrangeburn     5 30021 3 0"
  # onedropburn: added 2026-11-17 with the deck. Screened 16 five-game blocks (30001..30301 step 20, d3+d5, budget 0,
  # abandon_units 2000000, MTG_SLOW_GAME_MS=5000; logs/1dropburn/backstop_screen.*): s30281 ABANDONED one d5 game
  # at the cap; the tail is heavy for a 3-4-turn deck (most blocks have a 5-17 s game). 30261 had no game over 5 s
  # at either depth (~31k/23k units); 30161 (overnight) max 5.4 s. Heavy-deck size (5 games).
  "onedropburn      3 30261 5 0"
  "onedropburn      5 30261 5 0"
  # creatureburn: added 2026-11-20 with the deck. Screened 16 five-game blocks (30001..30301 step 20, d3+d5, budget 0,
  # abandon_units 2000000, MTG_SLOW_GAME_MS=5000; logs/creature-burn/backstop_screen.*): none abandoned, but the
  # tail is heavy (30221 d5 1.22M units / 105 s for 5 games; 36 games over 5 s). Clean blocks (no game over 5 s at
  # either depth): 30041, 30061, 30081, 30161, 30301. Regression 30161 (~19k/16k units), overnight 30081.
  "creatureburn     3 30161 5 0"
  "creatureburn     5 30161 5 0"
  # UNBUDGETED BACKSTOP (REGRESSION half; USER 2026-10-22). Every deck, at d3 AND its play depth, at
  # budget 0 (= unlimited). The tiers otherwise run only budgeted games, so a code path that runs only
  # without a budget (g_unbudgeted_play, Unlimited(), the lazy leaf) had nothing standing to catch a
  # break. This is a SMOKE of those paths, not a measurement of unbudgeted quality: a few games per
  # deck, kept to about 300 core-s per tier (about 15 s of wall on 24 threads). Never in smoke (USER).
  # SCREENED to exclude games that are degenerate TODAY. Unbudgeted play has a real tail: about 1 game in
  # 20 hits the 2,000,000-unit ceiling on several decks (Colossus, FiveColour, Hinata, Landfall,
  # Selesnya, Vampires, Snow, Bruna, Alchemist). Each block below finished every game, the slowest in
  # under about 15 s. Method: .claude/skills/regression-testing.md, "Unbudgeted backstop rows".
  # A block that turns degenerate LATER is the signal this exists for: regression.sh caps a budget-0
  # searched game at abandon_units=2000000, so the game is abandoned deterministically, the case's
  # avg/digest moves and the tier FAILS (detect, then fix the regression), instead of hanging.
  # It also gives these rows weight 1, so they start before every weight-0 job instead of sorting
  # last (budget 0 < any budget in the batch's depth/budget order) and stretching the tail.
  # Seeds: mostly 30001; the overnight half uses disjoint blocks. Bases are spaced wider than the game count.
  # The heavy decks carry 3-5 games, FiveColour/Landfall 10, everyone else 20.
  "alchemist        3 30211   5 0"
  "alchemist        5 30211   5 0"
  "angels           3 30001  20 0"
  "angels           5 30001  20 0"
  "antilife         3 30001  20 0"
  "antilife         5 30001  20 0"
  "auras            3 30001  20 0"
  "auras            5 30001  20 0"
  "breaching        3 30001  20 0"
  "breaching        5 30001  20 0"
  "bruna            3 30221   3 0"
  "bruna            5 30221   3 0"
  "burn             3 30001  20 0"
  # Donate: 16 d5 and 12 d3 three-game blocks screened at budget 0 with
  # abandon_units 2000000 (2026-12-11). These blocks completed all games;
  # d3 s30161 used 31.6 core-s, d5 s30301 used 67.4 core-s.
  "donate           3 30161   3 0"
  "donate           5 30301   3 0"
  # Buyback unlimited backstop (2026-12-15): budget-0 play is DEGENERATE on this deck -- screened 28 blocks
  # (30001..30541 step 20, 3 games each, d3+d5, abandon_units 2000000, MTG_SLOW_GAME_MS=5000; binary a40770285,
  # 6 then 24 workers): 87 of 168 games hit the 2M-unit cap, and a finishing game costs up to ~320 core-s. Blocks
  # whose gi0 finishes at BOTH depths: 30081, 30241, 30301, 30361, 30381, 30501. 30081 is the cheapest whose first
  # TWO games do (d3 314k + 32k units, d5 25k + 15k; ~43 core-s), so 30081 x2 here, 30241 and 30361 (gi0 each) in
  # OVERNIGHT. Re-checked under the shipped search_leaf_depth 0 (2026-12-15): d3 22,110 units (avg 5.0), d5 39,683
  # (byte-identical: the lazy leaf owns an unlimited search).
  "buyback          3 30081   2 0"
  "buyback          5 30081   2 0"
  "burn             5 30001  20 0"
  "colossus         3 30001  20 0"
  "colossus         5 30001  20 0"
  "creature_giving  3 30001  20 0"
  "creature_giving  5 30001  20 0"
  "critter          3 30001  20 0"
  "critter          5 30001  20 0"
  # Curses: 28 three-game blocks at d3+d5 screened with budget 0 / abandon_units 2000000 (2026-12-28).
  # Historical screen had 58/168 abandonments; selected 30301x3 is rechecked on bucket checkpoint272de0274,
  # max_turns8: d3 3.395s/88916units, d5 8.486s/212502units; all6games complete, maximum5.952s.
  "curses           3 30301   3 0"
  "curses           5 30301   3 0"
  "lhc              3 30001  20 0"
  "lhc              5 30001  20 0"
  "clerics          3 30001  20 0"
  "clerics          5 30001  20 0"
  "dragons          3 30001  20 0"
  "dragons          5 30001  20 0"
  "dragonstorm      3 30201   3 0"
  "dragonstorm      5 30201   3 0"
  "edf              3 30001  20 0"
  "edf              5 30001  20 0"
  "fivecolour       3 30331  10 0"
  "fivecolour       5 30331  10 0"
  "fluctuator       3 30001  20 0"
  "fluctuator       5 30001  20 0"
  "fungusv3         3 30001  20 0"
  "fungusv3         5 30001  20 0"
  "galadriel        3 30001  20 0"
  "galadriel        5 30001  20 0"
  "giants           3 30001  20 0"
  "giants           5 30001  20 0"
  "goblins          3 30001  20 0"
  "goblins          5 30001  20 0"
  "hinata           3 30001   5 0"
  "hinata           5 30001   5 0"
  "jumbo            3 30001  20 0"
  "jumbo            5 30001  20 0"
  "kittyv3          3 30301  20 0"
  "kittyv3          5 30301  20 0"
  "knights          3 30001  20 0"
  "knights          5 30001  20 0"
  "landfall         3 30311  10 0"
  "landfall         5 30311  10 0"
  # elementals: added 2026-10-27 (it entered the suite 10-19, before the backstop). Screened 16 five-game blocks at
  # d3/d5: all clean but s30141 (one game hit the 2,000,000-unit cap at d3). Slowest kept game ~2 s.
  "elementals       3 30001   5 0"
  "elementals       5 30001   5 0"
  # niv: NO backstop block yet (2026-10-22, owed). The screen (5-game blocks at 30401-30471, d3 and d5) abandoned
  # 1-3 games in EVERY block, and the games that finished spent ~30-70 s each on work the unit meter does not count,
  # so abandon_units cannot bound them. The deck entered the budgeted tiers without it so its mulligan generation
  # (USER 2026-10-22) has GT under it; the block lands with the uncharged-work fix (docs/design/analysis-NivMizzetCombo.md).
  # martyr: added 2026-11-10 with the deck. Screened 16 five-game blocks (30001..30301 step 20, d3+d5, budget 0,
  # abandon_units 2000000): d5 abandoned 7 of 80 games (blocks 30041/30101/30121/30161/30241/30281); 30201 and 30301
  # finished every game at both depths (~0.28M units per block, ~13 core-s single-thread). Heavy-deck size (5 games).
  "martyr           3 30201   5 0"
  "martyr           5 30201   5 0"
  # redelem: added 2026-11-14 with the deck. Screened 16 five-game blocks (30001..30301 step 20, d3+d5, budget 0,
  # abandon_units 2000000): NO block abandoned a game, but the tail is heavy (s30121 d5 one game 0.97M units / 60 s;
  # s30041 and s30301 one 18-22 s game each). 30201 and 30241 had no game over 5 s at either depth (~11-15k units
  # per d5 block). Heavy-deck size (5 games). This deck spends ~130 us of wall per search unit unbudgeted.
  "redelem          3 30201   5 0"
  "redelem          5 30201   5 0"
  "melira           3 30001  20 0"
  "melira           5 30001  20 0"
  "minotaur         3 30001  20 0"
  "minotaur         5 30001  20 0"
  "mirrorwing       3 30001  20 0"
  "mirrorwing       5 30001  20 0"
  "pd               3 30001   5 0"
  "pd               5 30001   5 0"
  "pirates          3 30001  20 0"
  "pirates          5 30001  20 0"
  # selesnyav2: screened 2026-10-22 over 18 candidate blocks (30001..30341 step 20, d3+d5, 20 games, budget 0,
  # abandon_units 2000000): 30061 finished every game, the costliest 211k units (~8 s on a loaded box).
  "selesnyav2       3 30061  20 0"
  "selesnyav2       5 30061  20 0"
  "slivers          3 30001  20 0"
  "slivers          5 30001  20 0"
  "snow             3 30001   3 0"
  "snow             5 30001   3 0"
  "soldiers         3 30001  20 0"
  "soldiers         5 30001  20 0"
  # spirits: added 2026-11-13 with the deck. Screened 12 twenty-game blocks (30001..30221 step 20, d3+d5, budget 0,
  # abandon_units 2000000, MTG_SLOW_GAME_MS=5000, 32 threads): 10 of 469 games hit the cap (blocks 30001/30021/30041/
  # 30101/30161/30221). 30181 finished every game with none over 5 s at either depth (19.2 + 4.4 core-s, 0.87M units).
  "spirits          3 30181  20 0"
  "spirits          5 30181  20 0"
  # Merfolk Turns unlimited backstop: s30131 (three games) completed at both d3/d5
  # below the 2e6-unit cap; d3 7.2 and d5 9.7 core-s in the screening batch.
  "merfolkturns     3 30131   3 0"
  "merfolkturns     5 30131   3 0"
  "stompy           3 30001  20 0"
  "stompy           5 30001  20 0"
  "th               3 30001  20 0"
  "th               5 30001  20 0"
  "vampires         3 30001  20 0"
  "vampires         5 30001  20 0"
  "whiteknights     3 30001  20 0"
  "whiteknights     5 30001  20 0"
  # fungus: Hinata's sizing (d0 full + d3/d5 at both seeds).
  # STALE COST NOTE, CORRECTED 2026-10-01 -- the numbers that were here are HISTORY, not a current
  # cost, and must not be used to size or gate anything. They read: "1,331.1s CPU = the suite's
  # heaviest. HALF OF IT IS SIX GAMES: seeds 2085/2031/3095 are pathological at BOTH d3 and d5
  # (d3_s2002 gi83 alone is 208s of that case's 507s)."
  # The prune work since (sac-outlet count pool, spore pool, the searched second main, per-subset
  # payability, FodderIndex, WasteIndex) has collected nearly all of that: d3_s2002 now runs its 200
  # games in 23.4s CPU single-threaded (measured --threads 1, 2026-10-01) against the 507s above, and
  # gi83 replayed alone (--seed 2085 --game-index 83 --games 1) wins on turn 5 with 2,657 enumeration
  # calls -- it is not a heavy game any more. Only that ONE cell was re-measured, so the block total
  # above is simply unknown, not 1,331.1s.
  # The GATED figure is test/suite_cost.json (refill with `suite_gate.py --measure-all` off ONE pooled
  # tier run, never a per-deck loop). See docs/design/fungus-token-search-cost.md and
  # docs/design/fungus-slow-rollout-diagnosis-2026-09-30.md.
  "fungusv3  0 2002 1000 0"
  "fungusv3   3  2002    75 10"
  "fungusv3   5  2002   250 20"
  "fungusv3   5  3003   250 20"
  "slivers 0 2002 1000 0"
  "slivers    3  2002   125 10"
  "slivers    5  2002   650 20"
  "slivers    5  3003   650 20"
  "burn    0 2002 1000 0"
  "burn       3  2002   175 10"
  "burn       5  2002   900 30"
  "burn       5  3003   900 30"
  "cmcburn 0 2002 1000 0"
  "cmcburn    3 2002   75 10"
  "cmcburn    5 2002  150 20"
  "cmcburn    5 3003  150 20"
  "th      0 2002 1000 0"
  "th         3  2002   175 10"
  "th         5  2002   600 40"
  "th         5  3003   600 40"
  "knights 0 2002 1000 0"
  "knights    3  2002   100 10"
  "knights    5  2002   500 20"
  "knights    5  3003   500 20"
  # whiteknights: knights' sizing, disjoint seeds from smoke (1001). ~40 core-s total.
  "whiteknights 0 2002 1000 0"
  "whiteknights 3  2002   100 10"
  "whiteknights 5  2002   500 20"
  "whiteknights 5  3003   500 20"
  "kithkin 0 2002 1000 0"
  "kithkin 3  2002   100 10"
  "kithkin 5  2002   500 30"
  "kithkin 5  3003   500 30"
  # antilife: re-added at 1/10 virtual-ms (see smoke block + search-perf-investigation memory).
  "antilife 0 2002 1000 0"
  "antilife   3  2002   100 10"
  "antilife   5  2002   500 20"
  "antilife   5  3003   500 20"
  # hinata: d0 full + d3/d5 at both seeds (affordable since the max-mana gate; see SMOKE block).
  # Sized a touch under the other decks (~0.59/1.25 s/game); heaviest job d5 100g ~125 s single-thread.
  "hinata  0 2002 1000 0"
  "hinata     3  2002    75 10"
  "hinata     5  2002   150 30"
  "hinata     5  3003   150 30"
  # Beasts: admitted at 2.62x Hinata in the same-run PGO cost gate.
  "beasts  0  2002 1000  0"
  "beasts  3  2002   50 10"
  "beasts  5  2002   50 30"
  "beasts  5  3003   50 30"
  "beasts2hg 5 2002 25 30"
  "beasts2hg 5 3003 25 30"
  # Gods: provisional pre-artifact entry rows for the same-run Hinata cost gate.
  "gods       0  2002  1000  0"
  "gods       3  2002    50 10"
  "gods       5  2002    50 20"
  "gods2hg    5  2002    50 20"
  # Cyclone: both seeds at each searched shape, with bottoming on and no artifacts yet.
  "cyclone 0 2002 1000 0"
  "cyclone 3 2002   75 10"
  "cyclone 3 3003   75 10"
  "cyclone 5 2002  150 20"
  "cyclone 5 3003  150 20"
  # Shadowborn: both seeds at each searched shape, before its keep table and value leaf.
  "shadowborn 0 2002 1000 0"
  "shadowborn 3 2002   75 10"
  "shadowborn 3 3003   75 10"
  "shadowborn 5 2002  150 20"
  "shadowborn 5 3003  150 20"
  # dragonstorm: two seeds at d3/d5 (~0.17/0.28 s/game -> ~4 min added; well under the 45-min budget).
  "dragonstorm 0 2002 1000 0"
  "dragonstorm 3  2002   100 10"
  "dragonstorm 5  2002   425 20"
  "dragonstorm 5  3003   425 20"
  # auras: burn-tier counts at gate budgets -- ~32 s added single-thread (see SMOKE block).
  "auras   0 2002 1000 0"
  "auras      3  2002   175 10"
  "auras      5  2002   900 20"
  "auras      5  3003   900 20"
  # goblins: two seeds at d3/d5 + d0 (cheap fast aggro; ~4 min added, well under budget).
  "goblins 0 2002 1000 0"
  "goblins    3  2002   100 10"
  "goblins    5  2002   250 60"
  "goblins    5  3003   250 60"
  # creature_giving: dragonstorm-mirror sizing (~6.5 min ST added; see SMOKE block for costs).
  "creature_giving 0 2002 1000 0"
  "creature_giving 3  2002   100 10"
  "creature_giving 5  2002   425 30"
  "creature_giving 5  3003   425 30"
  # mirrorwing: sizing inherited from the v1 list (~20 min ST budgeted); on the 2026-08-24
  # shipping list it actually costs ~2 min ST. See SMOKE block for the re-measured costs.
  "mirrorwing 0 2002 1000 0"
  "mirrorwing 3  2002    75 10"
  "mirrorwing 5  2002   225 20"
  "mirrorwing 5  3003   225 20"
  # fivecolour: hinata/mirrorwing-mirror sizing (~14 min ST added; see SMOKE block for costs).
  "fivecolour 0 2002 1000 0"
  "fivecolour 3  2002    75 10"
  "fivecolour 5  2002   200 40"
  "fivecolour 5  3003   200 40"
  # stompy: dragonstorm-style two-seed sweep (~8 min ST added at probed per-game costs).
  "stompy  0 2002 1000 0"
  "stompy     3  2002   100 10"
  "stompy     5  2002   500 20"
  "stompy     5  3003   500 20"
  "jumbo  0 2002 1000 0"
  "jumbo  3 2002  100 10"
  "jumbo  5 2002  500 20"
  "jumbo  5 3003  500 20"
  # minotaur: stompy-style two-seed sweep (~9 min ST added at the probed per-game costs; the
  # longest job, d5 x250, is ~158 s -- well inside the existing regression makespan).
  "minotaur 0 2002 1000 0"
  "minotaur   3  2002   100 10"
  "minotaur   5  2002   500 20"
  "minotaur   5  3003   500 20"
  # kittyv3: see the SMOKE block. The GATED cells (worst searched case d5 b20 = 1,514 ms/game,
  # 0.49x the 3,100 budget). v1 and v2 had blocks here until 2026-10-14; both were dropped when v3
  # was promoted to the shipped list.
  "kittyv3 0 2002 1000 0"
  "kittyv3    3  2002    25 10"
  "kittyv3    5  2002   150 14"
  "kittyv3    5  3003   150 14"
  # dragons: same shape (~26 min ST added at the probed costs; pools inside the existing makespan).
  "dragons 0 2002 1000 0"
  "dragons    3  2002   100 10"
  "dragons    5  2002   500 20"
  "dragons    5  3003   500 20"
  # Firebreathing baseline entry sample, measured before exhaustive mulligan work.
  "firebreathing 0 2002 1000 0"
  "firebreathing 3 2002  100 10"
  "firebreathing 5 2002  150 20"
  "firebreathing 5 3003  150 20"
  # Cipher baseline entry sample (Beasts-sized; no keep table yet).
  "cipher 0 2002 1000 0"
  "cipher 3 2002   50 10"
  "cipher 5 2002   50 20"
  "cipher 5 3003   50 20"
  # Cipher unlimited backstop (2026-12-24): 40 two-game blocks (30001..30079 step 2) at d3 and d5, budget 0, stopped at
  # 60k units a game. The deck's budget-0 tail is very heavy (a wider screen had d5 games of 5-20 minutes and nine at the
  # 2e6 cap), so only four blocks passed at either depth. 30017: d3 28 s, d5 21 s in total. Disjoint from overnight.
  "cipher 3 30017   2 0"
  "cipher 5 30017   2 0"
  # Panglacial Ramp baseline entry sample (see SMOKE; no keep table yet).
  "panglacial 0 2002 1000 0"
  "panglacial 3 2002   25 10"
  "panglacial 5 2002   25 20"
  "panglacial 5 3003   25 20"
  # Shrines baseline entry sample (see SMOKE; no keep table yet).
  "shrines 0 2002 1000 0"
  "shrines 3 2002   25 10"
  "shrines 5 2002   25 20"
  "shrines 5 3003   25 20"
  # Panglacial Ramp unlimited backstop (2026-12-26): two-game blocks at d3 and d5, budget 0. The budget-0 tail is very heavy
  # (30037 d5 reaches the 2e6-unit cap; most blocks hold a game of 60k units or more). Clean at both depths: 30001 (d3 7 s,
  # d5 2 s) here, 30121 (23 s, 22 s) in overnight.
  "panglacial 3 30001   2 0"
  "panglacial 5 30001   2 0"
  # Shrines unlimited backstop (2026-12-28): 13 two-game blocks screened (30001..30241 step 20, d3 + d5, abandon_units 2e6). About a
  # quarter of the d5 games run for minutes to an hour (mostly mulligan bottom trials: no keep table yet), so the rows are single games under 5 s.
  "shrines 3 30021   1 0"
  "shrines 5 30021   1 0"
  "shrines 3 30041   1 0"
  "shrines 5 30041   1 0"
  # breaching: kitty-shaped two-seed sweep at reduced counts (~0.38/0.56 s/game at the gate
  # budgets => ~7 min ST added, pools inside the existing makespan).
  "breaching 0 2002 1000 0"
  "breaching  3  2002   100 10"
  "breaching  5  2002   500 20"
  "breaching  5  3003   500 20"
  # critter: breaching-shaped two-seed sweep (~0.20/0.43 s/game at the gate budgets).
  "critter 0 2002 1000 0"
  "critter    3  2002   100 10"
  "critter    5  2002   500 80"
  "critter    5  3003   500 80"
  # lhc: LifegainHeliodCombo (see the SMOKE block) -- critter's two-seed shape.
  "lhc 0 2002 1000 0"
  "lhc        3  2002   100 10"
  "lhc        5  2002   500 20"
  "lhc        5  3003   500 20"
  # clerics: lhc's two-seed shape.
  "clerics 0 2002 1000 0"
  "clerics    3  2002   100 10"
  "clerics    5  2002   500 30"
  "clerics    5  3003   500 30"
  # melira: restored 2026-09-08 (see the SMOKE block).
  "melira 0 2002 1000 0"
  "melira     3  2002    25 10"
  "melira     5  2002    150 120"
  "melira     5  3003    150 120"
  # angels: ADDED 2026-09-18 (see the SMOKE block). ~77 core-s for this tier.
  "angels 0 2002 1000 0"
  "angels     3  2002   100 10"
  "angels     5  2002   500 20"
  "angels     5  3003   500 20"
  # 2HG gate, second seed (see the SMOKE block for the design): the seven 2HG-relevant decks at
  # d3, plus ONE d5 case (hinata2hg -- the value_play/deep-search path under two heads, covering
  # the Crackle declared-count search where the second face changes lethality). No canaries here
  # (smoke owns them); the deep default-settings 2HG coverage is the OVERNIGHT block below.
  "hinata2hg  5  2002    75 30"
  "cmcburn2hg 5 2002 75 20"
  "antilife2hg 5  2002   150 20"
  "minotaur2hg 5  2002   150 20"
  "goblins2hg 5  2002    75 60"
  "knights2hg 5  2002   100 20"
  "whiteknights2hg 5  2002   100 20"
  "fivecolour2hg 5  2002    75 40"
  "fluctuator2hg 5  2002   100 40"
  # angels2hg: antilife/minotaur sizing again (~10 core-s at 0.066 s/game).
  "angels2hg  5  2002   150 20"
  "firebreathing2hg 5 2002 50 20"
  "cipher2hg 5 2002 25 20"
  "cipher2hg 5 3003 25 20"
  "panglacial2hg 5 2002 12 20"
  "panglacial2hg 5 3003 12 20"
  "shrines2hg 5 2002 12 20"
  "shrines2hg 5 3003 12 20"
  # pd2hg: see the pd SMOKE block (a 2HG-relevant deck).
  "pd2hg      5  2002    75 20"
  # fluctuator: gate budgets at both seeds (~14 core-min). See the SMOKE block for measured costs.
  "fluctuator 0 2002 1000 0"
  "fluctuator 3  2002    50 10"
  "fluctuator 5  2002   200 40"
  "fluctuator 5  3003   200 40"
  # giants: see the SMOKE block. Unlike Snow, this deck is NOT seed-sensitive -- the regression
  # seeds are actually CHEAPER than the smoke seed, so the smoke counts carry across unchanged.
  # MEASURED IN THE TIER'S OWN SEEDS 2026-09-22: d3 b10 63.3/61.0 core-s at s2002/s3003
  # (0.422/0.407 s/game), d5 b20 79.3/51.4 (1.057/0.685). ~255 core-s total; budget is 45 min.
  # No game over 30 s, so it does not become the pole.
  "giants 0 2002 1000 0"
  "giants     3  2002    50 10"
  "giants     5  2002   200 20"
  "giants     5  3003   200 20"
  # pirates: see the SMOKE block.
  "pirates 0 2002 1000 0"
  "pirates    3  2002    50 10"
  "pirates    5  2002   200 20"
  "pirates    5  3003   200 20"
  # selesnyav2: see the SMOKE block.
  "selesnyav2 0 2002 1000 0"
  "selesnyav2 3  2002    50 10"
  "selesnyav2 5  2002   200 20"
  "selesnyav2 5  3003   200 20"
  "selesnyav22hg 5  2002   150 20"
  # soldiers: see the SMOKE block (pirates' counts).
  "soldiers 0 2002 1000 0"
  "soldiers   3  2002    50 10"
  "soldiers   5  2002   200 30"
  "soldiers   5  3003   200 30"
  # pd: see the SMOKE block. These are the GATED cells (worst searched case d5 b20 s3003).
  "pd 0 2002 1000 0"
  "pd         3  2002    25 10"
  "pd         5  2002    150 20"
  "pd         5  3003    150 20"
  # bruna: RESTORED 2026-10-09, see the SMOKE block.
  "bruna 0 2002 1000 0"
  "bruna      3  2002    50 10"
  "bruna      5  2002   150 20"
  "bruna      5  3003   150 20"
  # edf: see the SMOKE block.
  "edf 0 2002 1000 0"
  "edf        3  2002    25 10"
  "edf        5  2002    150 20"
  "edf        5  3003    150 20"
  # snow: see the SMOKE block. The regression seeds are the EXPENSIVE ones for this deck -- d3 b10
  # measured 2.489/2.167 s/game and d5 b20 1.783/2.515 at s2002/s3003, ~2.5x the smoke seed -- so
  # the counts are cut to 60/30 rather than carried across from smoke. MEASURED IN THE TIER:
  # d3 119.7/113.9 core-s, d5 59.2/100.3, ~394 core-s total, makespan 69s -> 97s. Budget is 45 min.
  # The worst single game in the measured windows is 59.6 s, under the tier's own makespan, so Snow
  # does not become the pole.
  "snow 0 2002 1000 0"
  "snow       3  2002    25 10"
  "snow       5  2002    150 20"
  "snow       5  3003    150 20"
  # landfall: see the SMOKE block.
  "landfall 0 2002 1000 0"
  "landfall   3  2002    25 10"
  "landfall   5  2002    150 20"
  "landfall   5  3003    150 20"
  # galadriel: see the SMOKE block.
  "galadriel 0 2002 1000 0"
  "galadriel  3  2002    50 10"
  "galadriel  5  2002   200 20"
  "galadriel  5  3003   200 20"
  "galadriel2hg 5  2002   150 20"
  # niv: see the SMOKE block.
  "niv 0 2002 1000 0"
  "niv        3  2002    25 10"
  "niv        5  2002    150 20"
  "niv        5  3003    150 20"
  "niv2hg     5  2002    75 20"
  # colossus: see the SMOKE block.
  "colossus 0 2002 1000 0"
  "colossus   3  2002    50 10"
  "colossus   5  2002   200 20"
  "colossus   5  3003   200 20"
  # vampires: see the SMOKE block.
  "vampires 0 2002 1000 0"
  "vampires   3  2002    50 10"
  "vampires   5  2002   200 20"
  "vampires   5  3003   200 20"
  "vampires2hg 5  2002   100 20"
  # alchemist: see the SMOKE block.
  "alchemist 0 2002 1000 0"
  "alchemist  3  2002    50 10"
  "alchemist  5  2002   175 20"
  "alchemist  5  3003   175 20"
  # elementals: see the SMOKE block.
  "elementals 0 2002 1000 0"
  "elementals 3  2002    50 10"
  "elementals 5  2002   150 20"
  "elementals 5  3003   150 20"
  # Midrange Burn: conservative Hinata-sized gate, shipped b20 play setting.
  "midrangeburn     0 2002 1000 0"
  "midrangeburn     3 2002   75 10"
  "midrangeburn     5 2002  150 20"
  "midrangeburn     5 3003  150 20"
  "midrangeburn2hg  5 2002   75 20"
  # 1 Drop Burn: see the SMOKE block.
  "onedropburn      0 2002 1000 0"
  "onedropburn      3 2002   75 10"
  "onedropburn      5 2002  150 20"
  "onedropburn      5 3003  150 20"
  "onedropburn2hg   5 2002   75 20"
  # Modern RW Burn: most searched games run at the shipped d5/b20 setting.
  "modernrwburn     0 2002 1000 0"
  "modernrwburn     3 2002   75 10"
  "modernrwburn     5 2002  150 20"
  "modernrwburn     5 3003  150 20"
  "modernrwburn2hg  5 2002   75 20"
  # Creature Burn: pre-keep-table rows at the shipped d5/b20 setting (1 Drop Burn's shape).
  "creatureburn     0 2002 1000 0"
  "creatureburn     3 2002   75 10"
  "creatureburn     5 2002  150 20"
  "creatureburn     5 3003  150 20"
  "creatureburn2hg  5 2002   75 20"
  # Creatureless Burn: provisional rows for the same-run Hinata cost gate.
  "creaturelessburn     0 2002 1000 0"
  "creaturelessburn     3 2002   75 10"
  "creaturelessburn     5 2002  150 20"
  "creaturelessburn     5 3003  150 20"
  "creaturelessburn2hg  5 2002   75 20"
  # Merfolk: provisional pre-keep-table ENTRY set; most searched games use play settings.
  "merfolk 0 2002 1000 0"
  "merfolk 3 2002   75 10"
  "merfolk 5 2002  150 20"
  "merfolk 5 3003  150 20"
  # martyr: see the SMOKE block.
  "martyr 0 2002 1000 0"
  "martyr     3  2002    50 10"
  "martyr     5  2002   150 20"
  "martyr     5  3003   150 20"
  "martyr2hg  5  2002    75 20"
  # redelem: see the SMOKE block.
  "redelem 0 2002 1000 0"
  "redelem    3  2002    50 10"
  "redelem    5  2002   150 30"
  "redelem    5  3003   150 30"
  # Spirits: pre-keep-table ENTRY set on the Merfolk template; most searched games use play settings.
  "spirits 0 2002 1000 0"
  "spirits 3 2002   75 10"
  "spirits 5 2002  150 20"
  "spirits 5 3003  150 20"
  "merfolkturns 0 2002 1000 0"
  "merfolkturns 3 2002   50 10"
  "merfolkturns 5 2002  150 20"
  "merfolkturns 5 3003  150 20"
  "treefolk 0 2002 1000 0"
  "treefolk 3 2002 75 10"
  "treefolk 5 2002 150 20"
  "treefolk 5 3003 150 20"
  "treefolk2hg 5 2002 30 20"
  # walls: ENTRY set, two d5/b20 play blocks + one d3/b10 sanity row (see the SMOKE block).
  "walls      0  2002 1000  0"
  "walls      3  2002   50 10"
  "walls      5  2002  150 20"
  "walls      5  3003  150 20"
  "walls2hg   5  2002   75 20"
  # blackdrain: ENTRY set, two d5/b20 play blocks + one d3/b10 sanity row (see the SMOKE block).
  "blackdrain    0  2002 1000  0"
  "blackdrain    3  2002   50 10"
  "blackdrain    5  2002  150 20"
  "blackdrain    5  3003  150 20"
  "blackdrain2hg 5  2002   75 20"
  # shades: ENTRY set, two d5/b20 play blocks + one d3/b10 sanity row (see the SMOKE block).
  "shades        0  2002 1000  0"
  "shades        3  2002   50 10"
  "shades        5  2002  150 20"
  "shades        5  3003  150 20"
  "shades2hg     5  2002   75 20"
  # greenstompy: ENTRY set, two d5/b20 play blocks + one d3/b10 sanity row (see the SMOKE block).
  "greenstompy   0  2002 1000  0"
  "greenstompy   3  2002   50 10"
  "greenstompy   5  2002  100 20"
  "greenstompy   5  3003  100 20"
  # recursion: ENTRY set, two d5/b20 play blocks + one d3/b10 sanity row (see the SMOKE block).
  "recursion     0  2002 1000  0"
  "recursion     3  2002   50 10"
  "recursion     5  2002  100 20"
  "recursion     5  3003  100 20"
  # Grozoth: pre-keep-table ENTRY set, sized from its heavy bottoming tail.
  "grozoth       0  2002 1000  0"
  "grozoth       3  2002    3 10"
  "grozoth       5  2002    5 20"
  "grozoth       5  3003    5 20"
  # Last Stand: two play-setting blocks and one smaller d3 sanity row.
  "laststand     0  2002 1000  0"
  "laststand     3  2002    3 10"
  "laststand     5  2002    5 20"
  "laststand     5  3003    5 20"
  # Walls unlimited backstop (2026-12-01): 16 5-game blocks screened at d3 and d5 (budget 0, abandon_units 2e6,
  # MTG_SLOW_GAME_MS=5000, 30001..30151 step 10, all 32 threads busy). The deck's budget-0 tail is heavy: 24 of 160
  # games hit the cap and blocks ran up to ~290 s. 30071 was the cheapest clean block (d3 17.5 s / 398K units, d5
  # 11.8 s / 309K units for 5 games, slowest game 8.4 s); keep it fixed. Disjoint from the overnight block (30151).
  "walls            3 30071   5 0"
  "walls            5 30071   5 0"
  # Black Drain unlimited backstop (2026-12-04): 30 5-game blocks screened at d3 and d5 (budget 0, abandon_units 2e6,
  # 30001..30291 step 10, 32 threads). 59 of 60 blocks finished every game; d5 s30101 abandoned gi=4 (investigated
  # in the analysis ledger). 30091 is the cheapest clean block (d3 0.57 s / 14K units, d5 0.40 s / 11K units for
  # 5 games); keep it fixed. Disjoint from the overnight block (30081).
  "blackdrain       3 30091   5 0"
  "blackdrain       5 30091   5 0"
  # Shades unlimited backstop (2026-12-15): 30 5-game blocks screened at d3 and d5 (budget 0, abandon_units 2e6,
  # MTG_SLOW_GAME_MS=5000, 30001..30291 step 10, 12 threads, plan-list work counted at the unlimited root). The deck's
  # budget-0 tail is heavy: 17 of 60 blocks abandoned a game at the cap (~450-500 s each) and most others carry a
  # 20-300 s game. Only 3 d3 blocks and 1 d5 block are clean (<= 15 s slowest). Regression takes the cleanest pair:
  # d3 30081 (19.6 s / 85K units, slowest 9.4 s) and d5 30041 (29.0 s / 166K units, slowest 11.4 s). Keep them fixed.
  "shades           3 30081   5 0"
  "shades           5 30041   5 0"
  # Green Stompy unlimited backstop (2026-12-20): 20-game blocks screened at d3 and d5 (budget 0, abandon_units 2e6,
  # MTG_SLOW_GAME_MS=5000, bases 30001 and 30101, 12 threads, contended). The budget-0 tail is heavy: s30101 games 0-2
  # run 66-127 s and d5 gi12 295 s / 1.66M units (under the cap). Regression takes 30001 games 0-4 (slowest 8.0 s, d3);
  # d3 and d5 play identically at budget 0 (same digest, as on every deck). Disjoint from the overnight block (30016).
  "greenstompy      3 30001   5 0"
  "greenstompy      5 30001   5 0"
  # Recursion unlimited backstop (2026-12-28): six 5-game blocks screened at d3 and d5 (budget 0, abandon_units 2e6,
  # MTG_SLOW_GAME_MS=5000, bases 30001..30051 step 10, binary f24541919 src, 2 threads on 3 pinned CPUs, contended
  # ~2.4x wall/CPU). Budget-0 play is heavy on this deck: 15 of 60 games hit the 2M-unit cap and finishing games run
  # up to 1.89M units. 30051 is the only block whose first three games finish cheaply at both depths (d3 108k / <5 s
  # / 137k units, d5 34k / 18k / 9k; ~37 / ~0 / 48 s and 20 / 8 / 7 s contended wall). Disjoint from the overnight
  # blocks (30031, 30011).
  "recursion        3 30051   3 0"
  "recursion        5 30051   3 0"
)

# overnight: wide multi-seed sweep -- 4 seeds, large game counts for tight statistics.
# Budgets are MORE GENEROUS than the gate modes (8 h budget allows it): deeper search
# explores rarer states and catches edge-case bugs the converged gate budgets miss --
# even where it doesn't change avg win turn. Generosity is spent on the CHEAP decks
# (th/burn at 80/80); slivers stays low (10/20 -- it spins on its heavy tail and its
# 1000g x4-seed counts make a big budget a multi-hour sink for zero benefit); knights
# gets a modest bump (20/40). See search-perf-investigation memory.
#
# SEED SPACING (fixed 2026-08-02 -- the d0 rows were overlapping). A game's identity is
# base_seed + game_index, so a case with base B and N games OWNS effective seeds [B, B+N-1].
# Two cases at the same depth whose ranges touch are NOT independent replicates -- they
# replay the same games and a "4 seeds all agree" reads as 4x more evidence than it is.
# The d0 rows run 2000 games but sat on bases spaced 1001 (4004/5005/6006/7007), so each
# overlapped its neighbour by 999 games: 8000 games reported, 5003 distinct. All 9 decks,
# 27 overlapping pairs. d0 now uses 4004/6006/8008/10010 (spacing 2002 > 2000 games).
# d3/d5 run 1000 games on the 1001-spaced bases and were already disjoint -- by ONE seed,
# so if you ever raise a d3/d5 game count above 1001 you MUST re-space those too.
# Rule: bases must be spaced STRICTLY WIDER than the per-case game count.
# See .claude/skills/regression-testing.md rule 7 and
# docs/design/searched-design-audit-blind-spots.md ("Method trap: overlapping seed bases").
OVERNIGHT_CASES=(
  "creaturelessburn 3 30061 3 0"
  "creaturelessburn 5 30061 3 0"
  # Modern Auras: pre-artifact entry shape; see the SMOKE block.
  "modernauras 0  4004 2000  0"
  "modernauras 0  6006 2000  0"
  "modernauras 0  8008 2000  0"
  "modernauras 0 10010 2000  0"
  "modernauras 3  4004   25 10"
  "modernauras 5  4004  300 20"
  "modernauras 5  5005  300 20"
  "modernauras 5  6006  300 20"
  "modernauras 5  7007  300 20"
  "zombies       3 30381    5  0"
  "zombies       5 30381    5  0"
  "zombies       0  4004 2000  0"
  "zombies       0  6006 2000  0"
  "zombies       0  8008 2000  0"
  "zombies       0 10010 2000  0"
  # Zombies full post-keep sample: prior per-game costs project <0.5x Hinata's
  # overnight work for these rows, including the 2HG canaries.
  "zombies       3  4004 1000 10"
  "zombies       3  5005 1000 10"
  "zombies       3  6006 1000 10"
  "zombies       3  7007 1000 10"
  "zombies       5  4004  500 20"
  "zombies       5  5005  500 20"
  "zombies       5  6006  500 20"
  "zombies       5  7007  500 20"
  "zombies2hg    5  4004  100 20"
  "zombies2hg    5  5005  100 20"
  "zombies2hg    5  6006  100 20"
  "zombies2hg    5  7007  100 20"
  # mazesend: overnight ENTRY set before its keep table (2026-11-18; d0 4x2000, one d3 b10 sanity row, d5 4x300 b20
  # play rows). No mazesend2hg overnight rows: the deck reads no heads or starting life (see the SMOKE canary note).
  # Expand to the FULL set just before the keep table is adopted.
  "mazesend     0  4004 2000 0"
  "mazesend     0  6006 2000 0"
  "mazesend     0  8008 2000 0"
  "mazesend     0 10010 2000 0"
  "mazesend     3  4004   25 10"
  "mazesend     5  4004  425 20"
  "mazesend     5  5005  425 20"
  "mazesend     5  6006  425 20"
  "mazesend     5  7007  425 20"
  # worldfire: overnight ENTRY set (2026-11-21; Hinata's pre-keep-table shape, P5: one d3 sanity row). No
  # worldfire2hg overnight rows (the smoke/regression canary covers the 2HG team-life path).
  "worldfire    0  4004 2000 0"
  "worldfire    0  6006 2000 0"
  "worldfire    0  8008 2000 0"
  "worldfire    0 10010 2000 0"
  "worldfire    3  4004   25 10"
  "worldfire    5  4004  300 20"
  "worldfire    5  5005  300 20"
  "worldfire    5  6006  300 20"
  "worldfire    5  7007  300 20"
  # keepmana: overnight ENTRY set (2026-12-06; Hinata's pre-keep-table shape, P5: one d3 sanity row). No
  # keepmana2hg overnight rows (the smoke/regression canary covers the 2HG team-life path).
  "keepmana     0  4004 2000 0"
  "keepmana     0  6006 2000 0"
  "keepmana     0  8008 2000 0"
  "keepmana     0 10010 2000 0"
  "keepmana     3  4004   25 10"
  "keepmana     5  4004  300 20"
  "keepmana     5  5005  300 20"
  "keepmana     5  6006  300 20"
  "keepmana     5  7007  300 20"
  # Donate: overnight pre-artifact ENTRY set. Smoke carries the 2HG canary;
  # the overnight rows sample four independent play seeds.
  "donate       0  4004 2000 0"
  "donate       0  6006 2000 0"
  "donate       0  8008 2000 0"
  "donate       0 10010 2000 0"
  "donate       3  4004  400 10"
  "donate       3  5005  400 10"
  "donate       3  6006  400 10"
  "donate       3  7007  400 10"
  "donate       5  4004  300 20"
  "donate       5  5005  300 20"
  "donate       5  6006  300 20"
  "donate       5  7007  300 20"
  # buyback: overnight ENTRY set (2026-12-15; Hinata's pre-keep-table shape, P5: one d3 sanity row). No buyback2hg
  # overnight rows (the smoke canary covers the 2HG path).
  "buyback      0  4004 2000 0"
  "buyback      0  6006 2000 0"
  "buyback      0  8008 2000 0"
  "buyback      0 10010 2000 0"
  "buyback      3  4004   25 10"
  "buyback      5  4004  300 20"
  "buyback      5  5005  300 20"
  "buyback      5  6006  300 20"
  "buyback      5  7007  300 20"
  # coinflip: overnight ENTRY set (2026-12-09; Hinata's pre-keep-table shape, P5: one d3 sanity row). No
  # coinflip2hg overnight rows (the smoke/regression canary covers the 2HG path).
  "coinflip     0  4004 2000 0"
  "coinflip     0  6006 2000 0"
  "coinflip     0  8008 2000 0"
  "coinflip     0 10010 2000 0"
  "coinflip     3  4004   25 10"
  "coinflip     5  4004  300 20"
  "coinflip     5  5005  300 20"
  "coinflip     5  6006  300 20"
  "coinflip     5  7007  300 20"
  # cantrips: overnight ENTRY set (2026-12-26; Hinata's pre-keep-table shape, P5: one d3 sanity row). No
  # cantrips2hg overnight rows (the smoke/regression canary covers the 2HG path).
  "cantrips     0  4004 2000 0"
  "cantrips     0  6006 2000 0"
  "cantrips     0  8008 2000 0"
  "cantrips     0 10010 2000 0"
  "cantrips     3  4004   25 10"
  "cantrips     5  4004  300 20"
  "cantrips     5  5005  300 20"
  "cantrips     5  6006  300 20"
  "cantrips     5  7007  300 20"
  # wildpair: overnight ENTRY set (2026-12-28; the Cantrips shape). No wildpair2hg overnight rows.
  "wildpair     0  4004 2000 0"
  "wildpair     0  6006 2000 0"
  "wildpair     0  8008 2000 0"
  "wildpair     0 10010 2000 0"
  "wildpair     3  4004   25 10"
  "wildpair     5  4004  300 20"
  "wildpair     5  5005  300 20"
  "wildpair     5  6006  300 20"
  "wildpair     5  7007  300 20"
  # curses: overnight ENTRY set (2026-12-28; the Cantrips shape). No curses2hg overnight rows (the smoke/regression
  # canary covers the 2HG path).
  "curses       0  4004 2000 0"
  "curses       0  6006 2000 0"
  "curses       0  8008 2000 0"
  "curses       0 10010 2000 0"
  "curses       3  4004   25 10"
  "curses       5  4004  300 20"
  "curses       5  5005  300 20"
  "curses       5  6006  300 20"
  "curses       5  7007  300 20"
  # elves: overnight FULL set (2026-11-27, resized from the ENTRY set just before the keep-table adoption and
  # accepted with the profile ABSENT). Landfall's shape: similar per-game cost (suite_cost 1499 vs 1352 ms/game).
  # No elves2hg overnight rows (the smoke/regression canary covers the 2HG path).
  "elves        0  4004 2000 0"
  "elves        0  6006 2000 0"
  "elves        0  8008 2000 0"
  "elves        0 10010 2000 0"
  "elves        3  4004   75 10"
  "elves        5  4004  425 20"
  "elves        5  5005  425 20"
  "elves        5  6006  425 20"
  "elves        5  7007  425 20"
  # wwelves: overnight FULL set (2026-12-07, keep-table adoption): d5 play rows 300 -> 425 (Hinata's floor); entered
  # 2026-12-06 with the ENTRY set (P5: one d3 sanity row, as decks/Elves entered). No wwelves2hg overnight rows (the
  # smoke/regression canary covers the 2HG path).
  "wwelves      0  4004 2000 0"
  "wwelves      0  6006 2000 0"
  "wwelves      0  8008 2000 0"
  "wwelves      0 10010 2000 0"
  "wwelves      3  4004   25 10"
  "wwelves      5  4004  425 20"
  "wwelves      5  5005  425 20"
  "wwelves      5  6006  425 20"
  "wwelves      5  7007  425 20"
  # storagelands: overnight FULL set (2026-12-10; USER 2026-12-09: "yes, I suppose we should do
  # that when we are done with the value-leaf"): four d5 blocks at 425 games and one d3 block
  # at 125 games. The d0 controls stay fixed.
  # No storagelands2hg overnight rows (the smoke/regression canary covers the second-head X burn).
  "storagelands    0  4004 2000 0"
  "storagelands    0  6006 2000 0"
  "storagelands    0  8008 2000 0"
  "storagelands    0 10010 2000 0"
  "storagelands    3  4004  125 10"
  "storagelands    5  4004  425 30"
  "storagelands    5  5005  425 30"
  "storagelands    5  6006  425 30"
  "storagelands    5  7007  425 30"
  # Elves unlimited backstop: see the REGRESSION block (screen 2026-11-26).
  "elves        3 30381   20 0"
  "elves        5 30381   20 0"
  # Wellwisher Elves unlimited backstop: see the REGRESSION block (screen 2026-12-06).
  "wwelves      3 30261   20 0"
  "wwelves      5 30261   20 0"
  # Worldfire unlimited backstop: see the REGRESSION block (screen 2026-11-21); 30521 gi0 under 5 s at both depths.
  "worldfire    3 30521    1 0"
  "worldfire    5 30521    1 0"
  # Storage Lands unlimited backstop: see the REGRESSION block (screen 2026-11-28); 30301 gi0 under 5 s at both depths.
  "storagelands    3 30301    1 0"
  "storagelands    5 30301    1 0"
  # Keep Mana unlimited backstop: see the REGRESSION block (screen 2026-12-06); 30201 gi0 and 30181 gi0 under 5 s at
  # both depths.
  "keepmana     3 30201    1 0"
  "keepmana     5 30201    1 0"
  "keepmana     3 30181    1 0"
  "keepmana     5 30181    1 0"
  # Coin Flip unlimited backstop: see the REGRESSION block (screen 2026-12-10); 30381 and 30101 all 3 games cheap at
  # both depths.
  "coinflip     3 30381    3 0"
  "coinflip     5 30381    3 0"
  "coinflip     3 30101    3 0"
  "coinflip     5 30101    3 0"
  # Cantrips unlimited backstop: see the REGRESSION block (screen 2026-12-26). The only other clean game is d3
  # 30501 gi1: the row's seed is 30502 (= 30501 + 1) and the 6th column pins game_index 1, as in the screen. There is
  # NO overnight d5 row: no other d5 game in the 168-game screen finished under the 2M-unit cap.
  "cantrips     3 30502    1 0 1"
  # Wild Pair unlimited backstop: see the REGRESSION block (screen 2026-12-28). 30441: d3 1.44 s, d5 0.93 s (3 games).
  "wildpair     3 30441    3 0"
  "wildpair     5 30441    3 0"
  # Maze's End unlimited backstop: same 2026-11-18 screen (see the REGRESSION half). 30341 gi0 and 30441 gi0
  # finished under 5 s at both depths.
  "mazesend     3 30341    1 0"
  "mazesend     5 30341    1 0"
  "mazesend     3 30441    1 0"
  "mazesend     5 30441    1 0"
  # Mill: provisional entry rows for the same-run suite cost gate; resize after measurement.
  "mill 0 4004 100 0"
  "mill 3 4004   5 10"
  "mill 5 4004   5 20"
  "mill 5 5005   5 20"
  "mill2hg 5 4004 5 20"
  # boars: the overnight FULL set (2026-11-19, just before its keep-table adoption, accepted with the table
  # ABSENT first): the angels/pirates/galadriel standard shape -- d0 4x2000, one d3 b10 sanity row, d5 4x1425 b20
  # (the play setting), boars2hg d5 4x175 b20 (galadriel2hg's full shape). Entered 2026-11-13 at the ENTRY set (d3
  # 125 b10, d5 4x300 b20, 2hg 4x75 b20). Sized from the 2026-11-19 held-out adoption A/B (PGO, 24 workers busy):
  # WITH the table d5 b20 costs ~0.27 s/game thread-wall (2hg ~0.70 s), ~1/5 of the table-absent search units, so
  # the full set projects to ~0.6 worker-h (~1.6% of the 2026-11-12 overnight tier's 37.4 worker-h) -- less than
  # the ENTRY set cost without the table (~2.1 worker-h).
  # Play rows re-tuned b20 -> b40 on 2026-11-20 with the USER's d6/b40 play setting (Boars.value.json).
  "boars      0  4004 2000  0"
  "boars      0  6006 2000  0"
  "boars      0  8008 2000  0"
  "boars      0 10010 2000  0"
  "boars      3  4004  325 10"
  "boars      5  4004 1425 40"
  "boars      5  5005 1425 40"
  "boars      5  6006 1425 40"
  "boars      5  7007 1425 40"
  "boars2hg   5  4004  175 40"
  "boars2hg   5  5005  175 40"
  "boars2hg   5  6006  175 40"
  "boars2hg   5  7007  175 40"
  # sea: the overnight FULL set (2026-11-20, just before its keep-table adoption, accepted with the table ABSENT
  # first): the angels/pirates/galadriel/boars standard shape -- d0 4x2000, one d3 b10 sanity row, d5 4x1425 b20
  # (the play setting), sea2hg d5 4x175 b20. Entered 2026-11-17 at the ENTRY set (d3 125 b10, d5 4x300 b20, 2hg
  # 4x75 b20). Sized from the 2026-11-20 held-out adoption A/B (PGO, 24/24 workers busy): WITH the table d5 b20
  # costs ~0.70 s/game thread-wall (2hg ~1.43 s), 0.13x the table-absent search units, so the full set projects
  # to ~1.5 worker-h (Hinata's d5 rows ~2.3).
  "sea        0  4004 2000  0"
  "sea        0  6006 2000  0"
  "sea        0  8008 2000  0"
  "sea        0 10010 2000  0"
  "sea        3  4004  325 10"
  "sea        5  4004 1425 20"
  "sea        5  5005 1425 20"
  "sea        5  6006 1425 20"
  "sea        5  7007 1425 20"
  "sea2hg     5  4004  175 20"
  "sea2hg     5  5005  175 20"
  "sea2hg     5  6006  175 20"
  "sea2hg     5  7007  175 20"
  # Boars unlimited backstop (2026-11-13): 30101..30105 finished every game at d3 and d5 (budget 0,
  # abandon_units 2e6), each under 15 s. Disjoint from the regression block (30261).
  "boars            3 30101   5 0"
  "boars            5 30101   5 0"
  # Sea Creatures unlimited backstop (2026-11-17): block 30051 from the same screen (d5 16.5 s, slowest game 6.6 s;
  # d3 8.7 s). Disjoint from the regression block (30011).
  "sea              3 30051   5 0"
  "sea              5 30051   5 0"
  # stuffy: overnight ENTRY set before its keep table (2026-11-18; d0 4x2000, one d3 b10 sanity row, d5 4x300 b20
  # play rows, stuffy2hg d5 4x75 b20). Expand to the FULL set just before the keep table is adopted.
  "stuffy     0  4004 2000  0"
  "stuffy     0  6006 2000  0"
  "stuffy     0  8008 2000  0"
  "stuffy     0 10010 2000  0"
  "stuffy     3  4004  125 10"
  "stuffy     5  4004  300 20"
  "stuffy     5  5005  300 20"
  "stuffy     5  6006  300 20"
  "stuffy     5  7007  300 20"
  "stuffy2hg  5  4004   75 20"
  "stuffy2hg  5  5005   75 20"
  "stuffy2hg  5  6006   75 20"
  "stuffy2hg  5  7007   75 20"
  # Stuffy Doll unlimited backstop (2026-11-18): block 30091 from the same screen (d3 2.4 s, d5 0.8 s for 5 games, no
  # game over 5 s). Disjoint from the regression block (30071).
  "stuffy           3 30091   5 0"
  "stuffy           5 30091   5 0"
  # Morph: overnight ENTRY set before its keep table (d0 4x2000, d5 4x300 b20 play rows, one d3 b10
  # sanity row, one 2HG canary). Expand to the FULL set just before the keep table is adopted.
  "morph      0  4004 2000  0"
  "morph      0  6006 2000  0"
  "morph      0  8008 2000  0"
  "morph      0 10010 2000  0"
  "morph      3  4004  125 10"
  "morph      5  4004  300 20"
  "morph      5  5005  300 20"
  "morph      5  6006  300 20"
  "morph      5  7007  300 20"
  "morph2hg   5  4004  100 20"
  # Morph unlimited backstop: 30101..30120 screened (7 of 40 games hit the 2e6 cap, 30101 at both depths);
  # the 30108 block (5 games, re-screened at its own base) runs under 3 s per game at both depths.
  "morph            3 30108   5 0"
  "morph            5 30108   5 0"
  # Flicker: overnight ENTRY set before its keep table (d0 4x2000, d3 4x400 b10, d5 4x300 b20 play rows, one 2HG
  # canary). Expand to the FULL set just before the keep table is adopted.
  "flicker    0  4004 2000  0"
  "flicker    0  6006 2000  0"
  "flicker    0  8008 2000  0"
  "flicker    0 10010 2000  0"
  "flicker    3  4004  400 10"
  "flicker    3  5005  400 10"
  "flicker    3  6006  400 10"
  "flicker    3  7007  400 10"
  "flicker    5  4004  300 20"
  "flicker    5  5005  300 20"
  "flicker    5  6006  300 20"
  "flicker    5  7007  300 20"
  "flicker2hg 5  4004  100 20"
  # Flicker unlimited backstop: block 30041 from the same screen, re-screened at its own base: d3 x3 (max 25.5 s),
  # d5 x1 (11.9 s; the block's gi1/gi2 were 42/91 s). Disjoint from the regression block (30001).
  "flicker          3 30041   3 0"
  "flicker          5 30041   1 0"
  # Hydras: overnight ENTRY set before its keep table (d0 4x2000, d5 4x300 b20 play rows, one d3 b10
  # sanity row, one 2HG canary). Expand to the FULL set just before the keep table is adopted.
  "hydras     0  4004 2000  0"
  "hydras     0  6006 2000  0"
  "hydras     0  8008 2000  0"
  "hydras     0 10010 2000  0"
  "hydras     3  4004  125 10"
  "hydras     5  4004  300 20"
  "hydras     5  5005  300 20"
  "hydras     5  6006  300 20"
  "hydras     5  7007  300 20"
  "hydras2hg  5  4004  100 20"
  # Hydras unlimited backstop: 30101..30120 screened (30101 hits the 2e6 cap at d3 and d5, 30105 ~7 s);
  # the 30106 block (5 games, re-screened at its own base) runs under 1 s per game at both depths.
  "hydras           3 30106   5 0"
  "hydras           5 30106   5 0"
  # Extra Turns play rows meet the Hinata floor after keep-table adoption.
  "extraturns 0 4004 2000 0"
  "extraturns 0 6006 2000 0"
  "extraturns 0 8008 2000 0"
  "extraturns 0 10010 2000 0"
  "extraturns 3 4004 125 10"
  "extraturns 5 4004 425 20"
  "extraturns 5 5005 425 20"
  "extraturns 5 6006 425 20"
  "extraturns 5 7007 425 20"
  "extraturns2hg 5 4004 100 20"
  # Gods: provisional pre-artifact entry set. Expand after the keep table is adopted.
  "gods       0  4004 2000  0"
  "gods       3  4004   75 10"
  "gods       5  4004   75 20"
  "gods2hg    5  4004   50 20"
  # Cyclone unlimited backstop: screened 30051..30053 at d3 and d5; all six games
  # finished below the 2e6-unit per-game cap. Disjoint from the regression block.
  "cyclone          3 30051 3 0"
  "cyclone          5 30051 3 0"
  # Shadowborn unlimited backstop: screened 30081..30085 at d3 and d5, all under the 2e6 cap; disjoint from regression.
  "shadowborn       3 30081 3 0"
  "shadowborn       5 30081 3 0"
  # Midrange Burn backstop candidates: screen BEFORE admission as above (2e6 units).
  # 30041..30043 is disjoint from regression 30021..30023; both screened under 2e6 units.
  "midrangeburn     3 30041 3 0"
  "midrangeburn     5 30041 3 0"
  # onedropburn: see the REGRESSION backstop note (the other clean block).
  "onedropburn      3 30161 5 0"
  "onedropburn      5 30161 5 0"
  # creatureburn: see the REGRESSION backstop note (the other clean block).
  "creatureburn     3 30081 5 0"
  "creatureburn     5 30081 5 0"
  # UNBUDGETED BACKSTOP (OVERNIGHT half; USER 2026-10-22). Every deck, at d3 AND its play depth, at
  # budget 0 (= unlimited). The tiers otherwise run only budgeted games, so a code path that runs only
  # without a budget (g_unbudgeted_play, Unlimited(), the lazy leaf) had nothing standing to catch a
  # break. This is a SMOKE of those paths, not a measurement of unbudgeted quality: a few games per
  # deck, kept to about 300 core-s per tier (about 15 s of wall on 24 threads). Never in smoke (USER).
  # SCREENED to exclude games that are degenerate TODAY. Unbudgeted play has a real tail: about 1 game in
  # 20 hits the 2,000,000-unit ceiling on several decks (Colossus, FiveColour, Hinata, Landfall,
  # Selesnya, Vampires, Snow, Bruna, Alchemist). Each block below finished every game, the slowest in
  # under about 15 s. Method: .claude/skills/regression-testing.md, "Unbudgeted backstop rows".
  # A block that turns degenerate LATER is the signal this exists for: regression.sh caps a budget-0
  # searched game at abandon_units=2000000, so the game is abandoned deterministically, the case's
  # avg/digest moves and the tier FAILS (detect, then fix the regression), instead of hanging.
  # It also gives these rows weight 1, so they start before every weight-0 job instead of sorting
  # last (budget 0 < any budget in the batch's depth/budget order) and stretching the tail.
  # Seeds: mostly 30101; the regression half uses disjoint blocks. Bases are spaced wider than the game count.
  # The heavy decks carry 3-5 games, FiveColour/Landfall 10, everyone else 20.
  "alchemist        3 30101   5 0"
  "alchemist        5 30101   5 0"
  "angels           3 30101  20 0"
  "angels           5 30101  20 0"
  "antilife         3 30301  20 0"
  "antilife         5 30301  20 0"
  "auras            3 30101  20 0"
  "auras            5 30101  20 0"
  "breaching        3 30101  20 0"
  "breaching        5 30101  20 0"
  "bruna            3 30231   3 0"
  "bruna            5 30231   3 0"
  "burn             3 30101  20 0"
  # Disjoint Donate budget-0 backstop: s30221 finished all three games at both
  # depths (67.2 / 78.7 core-s at d3 / d5 in the same screen).
  "donate           3 30221   3 0"
  "donate           5 30221   3 0"
  # Buyback unlimited backstop: see the REGRESSION block (screen 2026-12-15); 30241 gi0 (d3 58k / d5 27k units) and
  # 30361 gi0 (d3 197k / d5 78k; the only block whose six games all finished) at both depths. Under the shipped
  # search_leaf_depth 0 (2026-12-15): 30241 d3 30,744 / d5 27,140 units, 30361 d3 29,128 / d5 77,564.
  "buyback          3 30241   1 0"
  "buyback          5 30241   1 0"
  "buyback          3 30361   1 0"
  "buyback          5 30361   1 0"
  "burn             5 30101  20 0"
  "colossus         3 30301  20 0"
  "colossus         5 30301  20 0"
  "creature_giving  3 30101  20 0"
  "creature_giving  5 30101  20 0"
  "critter          3 30101  20 0"
  "critter          5 30101  20 0"
  # Curses: disjoint 30381 gi0..1; gi2 excluded at screening (43.236s at d5). Current bucket checkpoint272de0274,
  # max_turns8: d3 6.738s/242453units, d5 7.450s/222702units; all4games complete, maximum5.435s.
  "curses           3 30381   2 0"
  "curses           5 30381   2 0"
  "lhc              3 30101  20 0"
  "lhc              5 30101  20 0"
  "clerics          3 30101  20 0"
  "clerics          5 30101  20 0"
  "dragons          3 30101  20 0"
  "dragons          5 30101  20 0"
  "dragonstorm      3 30211   3 0"
  "dragonstorm      5 30211   3 0"
  "edf              3 30101  20 0"
  "edf              5 30101  20 0"
  "fivecolour       3 30341  10 0"
  "fivecolour       5 30341  10 0"
  "fluctuator       3 30101  20 0"
  "fluctuator       5 30101  20 0"
  "fungusv3         3 30101  20 0"
  "fungusv3         5 30101  20 0"
  "galadriel        3 30101  20 0"
  "galadriel        5 30101  20 0"
  "giants           3 30101  20 0"
  "giants           5 30101  20 0"
  "goblins          3 30101  20 0"
  "goblins          5 30101  20 0"
  "hinata           3 30021   3 0"
  "hinata           5 30021   3 0"
  "kittyv3          3 30101  20 0"
  "kittyv3          5 30101  20 0"
  "knights          3 30101  20 0"
  "knights          5 30101  20 0"
  "landfall         3 30341  10 0"
  "landfall         5 30341  10 0"
  # elementals: added 2026-10-27 (it entered the suite 10-19, before the backstop). Screened 16 five-game blocks at
  # d3/d5: all clean but s30141 (one game hit the 2,000,000-unit cap at d3). Slowest kept game ~2 s.
  "elementals       3 30101   5 0"
  "elementals       5 30101   5 0"
  # niv: NO backstop block yet (2026-10-22, owed). The screen (5-game blocks at 30401-30471, d3 and d5) abandoned
  # 1-3 games in EVERY block, and the games that finished spent ~30-70 s each on work the unit meter does not count,
  # so abandon_units cannot bound them. The deck entered the budgeted tiers without it so its mulligan generation
  # (USER 2026-10-22) has GT under it; the block lands with the uncharged-work fix (docs/design/analysis-NivMizzetCombo.md).
  # martyr: see the REGRESSION backstop note (the other clean block).
  "martyr           3 30301   5 0"
  "martyr           5 30301   5 0"
  # redelem: see the REGRESSION backstop note (the other clean block).
  "redelem          3 30241   5 0"
  "redelem          5 30241   5 0"
  "melira           3 30101  20 0"
  "melira           5 30101  20 0"
  "minotaur         3 30101  20 0"
  "minotaur         5 30101  20 0"
  "mirrorwing       3 30101  20 0"
  "mirrorwing       5 30101  20 0"
  "pd               3 30101   5 0"
  "pd               5 30101   5 0"
  "pirates          3 30101  20 0"
  "pirates          5 30101  20 0"
  # selesnyav2: same 2026-10-22 screen; 30161 finished every game, the costliest 169k units (~10 s, loaded box).
  "selesnyav2       3 30161  20 0"
  "selesnyav2       5 30161  20 0"
  "slivers          3 30101  20 0"
  "slivers          5 30101  20 0"
  "snow             3 30211   3 0"
  "snow             5 30211   3 0"
  "soldiers         3 30101  20 0"
  "soldiers         5 30101  20 0"
  # spirits: same 2026-11-13 screen (see the REGRESSION half). 30081 finished every game at both depths; its first
  # 10 games (seeds 30081..30090) were all under 5 s (its one slow game, gi14 at d3 ~13 s, is outside the row).
  "spirits          3 30081  10 0"
  "spirits          5 30081  10 0"
  "stompy           3 30101  20 0"
  "stompy           5 30101  20 0"
  "jumbo            3 30101  20 0"
  "jumbo            5 30101  20 0"
  "th               3 30101  20 0"
  "th               5 30101  20 0"
  "vampires         3 30401  20 0"
  "vampires         5 30401  20 0"
  "whiteknights     3 30101  20 0"
  "whiteknights     5 30101  20 0"
  # fungus: Hinata's overnight sizing (scripts/fungus_regression_add.sh: d0 x4 @2000, d3 x4 @400 b10,
  # d5 x4 @300 b20, ~1.8 CPU-hours at this deck's measured rates). Added WITH its baseline 2026-09-27
  # (USER: "Let's add Fungus there as well. I never wanted to have things partly added.") -- it had
  # been parked pending the Fungus cost work, which left the deck in two of three tiers.
  # This is the ENTRY SET verbatim (regression-testing skill, "Sizing a deck's overnight rows"):
  # d0 4x2000, d3 4x400 b10, d5 4x300 b20. The retiring incumbent already sat on exactly this shape,
  # so the new list inherits it unchanged. EXPANDED to the standard FULL set 2026-10-17 (USER: "put
  # everything into the latest version" once v1 / candidate-b left the suite). The keep table landed
  # 2026-10-16 before this resize, so the resize re-defines these keys at the next overnight accept.
  # Measured 2026-10-17 (regression tier, Release): ~90 ms/searched game -> the full set is < 1 core-h.
  # (Superseded guidance kept below for the record:) EXPAND to the full set just BEFORE the keep table is
  # adopted, re-accepting these keys table-ABSENT first so the adoption diff is like-for-like -- a GT
  # key does not encode the game count, so a resize re-defines an existing key.
  "fungusv3  0  4004 2000 0"
  "fungusv3  0  6006 2000 0"
  "fungusv3  0  8008 2000 0"
  "fungusv3  0 10010 2000 0"
  "fungusv3   3  4004   325 10"
  "fungusv3   5  4004  1425 20"
  "fungusv3   5  5005  1425 20"
  "fungusv3   5  6006  1425 20"
  "fungusv3   5  7007  1425 20"
  "slivers 0 4004 2000 0"
  "slivers 0  6006 2000 0"
  "slivers 0  8008 2000 0"
  "slivers 0 10010 2000 0"
  "slivers    3  4004   325 10"
  "slivers    5  4004  1925 20"
  "slivers    5  5005  1925 20"
  "slivers    5  6006  1925 20"
  "slivers    5  7007  1925 20"
  "burn    0 4004 2000 0"
  "burn    0  6006 2000 0"
  "burn    0  8008 2000 0"
  "burn    0 10010 2000 0"
  "burn       3  4004   325 10"
  "burn       5  4004  1925 30"
  "burn       5  5005  1925 30"
  "burn       5  6006  1925 30"
  "burn       5  7007  1925 30"
  "cmcburn 0  4004 2000 0"
  "cmcburn 0  6006 2000 0"
  "cmcburn 0  8008 2000 0"
  "cmcburn 0 10010 2000 0"
  "cmcburn    3 4004  400 10"
  "cmcburn    3 5005  400 10"
  "cmcburn    3 6006  400 10"
  "cmcburn    3 7007  400 10"
  "cmcburn    5 4004  425 20"
  "cmcburn    5 5005  425 20"
  "cmcburn    5 6006  425 20"
  "cmcburn    5 7007  425 20"
  "th      0 4004 2000 0"
  "th      0  6006 2000 0"
  "th      0  8008 2000 0"
  "th      0 10010 2000 0"
  "th         3  4004   325 10"
  "th         5  4004  1925 40"
  "th         5  5005  1925 40"
  "th         5  6006  1925 40"
  "th         5  7007  1925 40"
  "knights 0 4004 2000 0"
  "knights 0  6006 2000 0"
  "knights 0  8008 2000 0"
  "knights 0 10010 2000 0"
  "knights    3  4004   325 10"
  "knights    5  4004  1925 20"
  "knights    5  5005  1925 20"
  "knights    5  6006  1925 20"
  "knights    5  7007  1925 20"
  # whiteknights: knights' 4-seed sweep. d0 ~19 core-s, d5 b40 ~36 core-s; the d3 b20 rows dominate at
  # ~220 core-s for the reason noted in the smoke block (shallow depth + starved budget is the costly
  # corner on this deck, not deep search). ~4.6 core-min for the tier, which is noise against the 8 h
  # wall budget -- no other deck needed trimming to fit it.
  "whiteknights 0 4004 2000 0"
  "whiteknights 0  6006 2000 0"
  "whiteknights 0  8008 2000 0"
  "whiteknights 0 10010 2000 0"
  "whiteknights 3  4004   325 10"
  "whiteknights 5  4004  1925 20"
  "whiteknights 5  5005  1925 20"
  "whiteknights 5  6006  1925 20"
  "whiteknights 5  7007  1925 20"
  "kithkin 0 4004 2000 0"
  "kithkin 0  6006 2000 0"
  "kithkin 0  8008 2000 0"
  "kithkin 0 10010 2000 0"
  "kithkin 3  4004   325 10"
  "kithkin 5  4004  1925 30"
  "kithkin 5  5005  1925 30"
  "kithkin 5  6006  1925 30"
  "kithkin 5  7007  1925 30"
  # antilife: re-added at 1/10 virtual-ms (see smoke block + search-perf-investigation memory).
  "antilife 0 4004 2000 0"
  "antilife 0  6006 2000 0"
  "antilife 0  8008 2000 0"
  "antilife 0 10010 2000 0"
  "antilife   3  4004   325 10"
  "antilife   5  4004  1925 20"
  "antilife   5  5005  1925 20"
  "antilife   5  6006  1925 20"
  "antilife   5  7007  1925 20"
  # hinata: the deep-search home. The max-mana backtracker gate (commit 9229b25) cut its combo search
  # ~15x (d3 5.9->0.47 s/game at session start; ~0.59/1.25 s/game d3/d5 tail-inclusive at THIS scale),
  # so the old tiny 40/25 sample is no longer necessary. Raised to 400 d3 / 300 d5 per seed = ~2449 s
  # single-thread total across the 4 seeds -- roughly on par with burn's deep-search cost, a real
  # sample without letting Hinata dominate the makespan (measured: no multi-minute blowups remain at
  # this scale). Still kept under the other decks' 1000/seed on purpose (Hinata is ~8x their per-game
  # cost). Re-measure the tail before raising further (a rare monster game could still surprise).
  "hinata  0 4004 2000 0"
  "hinata  0  6006 2000 0"
  "hinata  0  8008 2000 0"
  "hinata  0 10010 2000 0"
  "hinata     3  4004   125 10"
  "hinata     5  4004   425 30"
  "hinata     5  5005   425 30"
  "hinata     5  6006   425 30"
  "hinata     5  7007   425 30"
  # Beasts FULL set (2026-12-05, keep-table adoption): d5 play rows raised to Hinata's floor (425; 2HG 100).
  "beasts 0 4004 2000 0"
  "beasts 0 6006 2000 0"
  "beasts 0 8008 2000 0"
  "beasts 0 10010 2000 0"
  "beasts 3 4004 400 10"
  "beasts 3 5005 400 10"
  "beasts 3 6006 400 10"
  "beasts 3 7007 400 10"
  "beasts 5 4004 425 30"
  "beasts 5 5005 425 30"
  "beasts 5 6006 425 30"
  "beasts 5 7007 425 30"
  # Cyclone ENTRY set before its keep table (regression-testing skill): deep sample at
  # the shipped d3/b10 and d5/b20 shapes. Expand at keep-table adoption.
  "cyclone 0 4004 2000 0"
  "cyclone 0 6006 2000 0"
  "cyclone 0 8008 2000 0"
  "cyclone 0 10010 2000 0"
  "cyclone 3 4004  400 10"
  "cyclone 3 5005  400 10"
  "cyclone 3 6006  400 10"
  "cyclone 3 7007  400 10"
  "cyclone 5 4004  425 20"
  "cyclone 5 5005  425 20"
  "cyclone 5 6006  425 20"
  "cyclone 5 7007  425 20"
  # Shadowborn FULL set (keep table adopted 2026-11-04): play rows at Hinata's floor (4 x 425), one d3 b10
  # sanity row (USER 2026-10-27: play settings over d3). Cost 0.55x Hinata per game.
  "shadowborn 0 4004 2000 0"
  "shadowborn 0 6006 2000 0"
  "shadowborn 0 8008 2000 0"
  "shadowborn 0 10010 2000 0"
  "shadowborn 3 4004  125 10"
  "shadowborn 5 4004  425 20"
  "shadowborn 5 5005  425 20"
  "shadowborn 5 6006  425 20"
  "shadowborn 5 7007  425 20"
  # dragonstorm: 4-seed sweep at modest gate budgets (10/20) -- it's cheap, ~11 min total across seeds.
  "dragonstorm 0 4004 2000 0"
  "dragonstorm 0  6006 2000 0"
  "dragonstorm 0  8008 2000 0"
  "dragonstorm 0 10010 2000 0"
  "dragonstorm 3  4004   175 10"
  "dragonstorm 5  4004   750 20"
  "dragonstorm 5  5005   750 20"
  "dragonstorm 5  6006   750 20"
  "dragonstorm 5  7007   750 20"
  # auras: full burn-tier 1000g x 4 seeds -- it is cheap enough (see SMOKE block) that the deep
  # decks still own the makespan. Budgets are split on MEASUREMENT, not by mode convention:
  #   d5 stays at the gate budget 20 because it is CONVERGED there -- re-running all four overnight
  #     seeds at budget 80 reproduced all four play digests BYTE-IDENTICALLY (96deaf67/40d23059/
  #     1422766f/d0945e74) for ~the same wall time. Generosity at d5 is provably zero-value here.
  #   d3 gets the generous 80 (the burn/th overnight level): unlike d5 it is NOT converged at 10 --
  #     budget 80 moved every seed's digest and shaved ~0.004 avg turns. That is noise on the
  #     metric, but it is real extra state exploration, which is what the overnight budget is for.
  #     Cost measured at 0.066 s/game vs 0.023 (2.8x) = ~4 min single-thread across the 4 seeds.
  "auras   0 4004 2000 0"
  "auras   0  6006 2000 0"
  "auras   0  8008 2000 0"
  "auras   0 10010 2000 0"
  "auras      3  4004   325 10"
  "auras      5  4004  1925 20"
  "auras      5  5005  1925 20"
  "auras      5  6006  1925 20"
  "auras      5  7007  1925 20"
  # goblins: wide 4-seed sweep (cheap fast aggro; d3/d5 sized like knights/dragonstorm).
  "goblins 0 4004 2000 0"
  "goblins 0  6006 2000 0"
  "goblins 0  8008 2000 0"
  "goblins 0 10010 2000 0"
  "goblins    3  4004   325 10"
  "goblins    5  4004  1650 60"
  "goblins    5  5005  1650 60"
  "goblins    5  6006  1650 60"
  "goblins    5  7007  1650 60"
  # creature_giving: goblins-style generosity (d3 b20 / d5 b40, ~2x the gate budgets) at
  # dragonstorm-style d5 counts -- d5 b40 is the deck's expensive axis (~1 s/game ST est.),
  # so 500g x 4 seeds keeps it ~35 min ST. d3 1000g <= 1001 seed spacing; d0 2000g on the
  # 2002-spaced bases (see SEED SPACING note above).
  "creature_giving 0 4004 2000 0"
  "creature_giving 0  6006 2000 0"
  "creature_giving 0  8008 2000 0"
  "creature_giving 0 10010 2000 0"
  "creature_giving 3  4004   325 10"
  "creature_giving 5  4004  1425 30"
  "creature_giving 5  5005  1425 30"
  "creature_giving 5  6006  1425 30"
  "creature_giving 5  7007  1425 30"
  # mirrorwing: sizing inherited from the v1 list (~60 min ST budgeted, when this was the heaviest
  # suite deck per game after slivers); on the 2026-08-24 shipping list it costs ~10 min ST.
  # Deeper budgets deliberately NOT raised until a b-sweep motivates them.
  "mirrorwing 0 4004 2000 0"
  "mirrorwing 0 6006 2000 0"
  "mirrorwing 0 8008 2000 0"
  "mirrorwing 0 10010 2000 0"
  "mirrorwing 3  4004   125 10"
  "mirrorwing 5  4004   675 20"
  "mirrorwing 5  5005   675 20"
  "mirrorwing 5  6006   675 20"
  "mirrorwing 5  7007   675 20"
  # fivecolour: hinata/mirrorwing-mirror overnight sizing (~70 min ST added; now the costliest deck
  # per game in the suite). Budgets deliberately left at the gate values -- the d5 case runs at the
  # value block's depth 6, so a generous budget here would change the shipped config, not stress it.
  "fivecolour 0 4004 2000 0"
  "fivecolour 0 6006 2000 0"
  "fivecolour 0 8008 2000 0"
  "fivecolour 0 10010 2000 0"
  "fivecolour 3  4004   125 10"
  "fivecolour 5  4004   550 40"
  "fivecolour 5  5005   550 40"
  "fivecolour 5  6006   550 40"
  "fivecolour 5  7007   550 40"
  # stompy: creature_giving-style generosity (d3 b20 / d5 b40, ~2x the gate budgets) --
  # ~70 min ST added (d3 ~0.45 s/game, d5 b40 ~1.2 s/game est. from the gate-budget probe).
  # d0 on the 2002-spaced bases per the SEED SPACING rule above.
  "stompy  0 4004 2000 0"
  "stompy  0  6006 2000 0"
  "stompy  0  8008 2000 0"
  "stompy  0 10010 2000 0"
  "stompy     3  4004   325 10"
  "stompy     5  4004  1425 20"
  "stompy     5  5005  1425 20"
  "stompy     5  6006  1425 20"
  "stompy     5  7007  1425 20"
  # jumbo: overnight FULL set after adopting its exhaustive keep profile.
  "jumbo 0  4004 2000 0"
  "jumbo 0  6006 2000 0"
  "jumbo 0  8008 2000 0"
  "jumbo 0 10010 2000 0"
  "jumbo 3 4004 1000 20"
  "jumbo 3 5005 1000 20"
  "jumbo 3 6006 1000 20"
  "jumbo 3 7007 1000 20"
  "jumbo 5 4004 500 20"
  "jumbo 5 5005 500 20"
  "jumbo 5 6006 500 20"
  "jumbo 5 7007 500 20"
  # minotaur: stompy-shaped four-seed deep sweep at 2x the gate budgets (d3 b20 / d5 b40).
  # At the probed costs that is ~4x1000x0.39 s + 4x500x0.63 s ~= 47 min single-thread, pooled.
  "minotaur 0  4004 2000 0"
  "minotaur 0  6006 2000 0"
  "minotaur 0  8008 2000 0"
  "minotaur 0 10010 2000 0"
  "minotaur   3  4004   325 10"
  "minotaur   5  4004  1425 20"
  "minotaur   5  5005  1425 20"
  "minotaur   5  6006  1425 20"
  "minotaur   5  7007  1425 20"
  # kittyv3: see the SMOKE block. EXPANDED at the keep-table adoption, 2026-10-14 -- the ENTRY-style
  # quarter shape it used to carry (shared with the since-dropped kittyv2) existed because a deck
  # WITHOUT a keep table is at its
  # most expensive: every mulliganed game plays out each candidate bottom as a full game. v3's
  # exhaustive table (a9a17e64) replaces that with a lookup and MEASURED 2.90x (d3) / 2.99x (d5)
  # fewer search units per game, so the saving buys sample instead of being banked.
  #
  # SIZED BY THE USER, 2026-10-14: *"In my mind it kind of fits more in the middle tier, though,
  # along with Dragonstorm, Fluctuator etc. at about 3000 games."* So this is EXACTLY fluctuator's
  # overnight shape -- same depths, same budgets, same counts -- rather than invented numbers:
  # d3 4x500 b20 + d5 4x250 b40 = 3,000 searched games (2x the old 1,500).
  #
  # COST, from the 2026-10-14 tier (424 jobs, 9.4 worker-h) where v3 measured 2.1% / 0.20 worker-h
  # at the old counts: 96% of its cost is searched (d3 68%, d5 28%), so 2x searched lands at ~0.39
  # worker-h = ~4.1% of the tier. That is LESS than the ~5.8% the tier was paying for this deck
  # yesterday (same rows, table absent), so the expansion is a net cost REDUCTION that still
  # doubles the sample.
  #
  # v1 (6,000 searched, 7.6% of the tier) and kittyv2 (1,500, 3.4%) WERE DROPPED on 2026-10-14,
  # once v3 was shown to beat v2 at d5 (see the SMOKE block for the numbers), freeing ~11% of the
  # tier. Their references are kept and still replayed: *"The only games we will continue to play
  # from the old lists should be the references. We'll hold on to those."* That is safe because
  # test/viewer_protocol_check.py derives references/<dir> -> decks/... FROM THE FOLDER LAYOUT,
  # globbing references/** recursively, and never reads regression_cases.sh -- so removing a case
  # cannot stop a reference being replayed, and an archived list keeps its bench either way.
  "kittyv3 0  4004 2000 0"
  "kittyv3 0  6006 2000 0"
  "kittyv3 0  8008 2000 0"
  "kittyv3 0 10010 2000 0"
  "kittyv3    3  4004   175 10"
  "kittyv3    5  4004   700 14"
  "kittyv3    5  5005   700 14"
  "kittyv3    5  6006   700 14"
  "kittyv3    5  7007   700 14"
  # dragons: same shape. Probed at b20/b40: d3 ~1.39 s/game, d5 ~3.60 s/game (0.54x/0.45x
  # minotaur) => ~3.6 core-hours added. Combined with kitty this is ~+5.4 core-hours on a tier
  # that ran ~9.6 core-hours, i.e. ~40 min wall on a free box against an 8 h budget.
  "dragons 0  4004 2000 0"
  "dragons 0  6006 2000 0"
  "dragons 0  8008 2000 0"
  "dragons 0 10010 2000 0"
  "dragons    3  4004   325 10"
  "dragons    5  4004  1425 20"
  "dragons    5  5005  1425 20"
  "dragons    5  6006  1425 20"
  "dragons    5  7007  1425 20"
  # Firebreathing overnight ENTRY set (no exhaustive keep table yet).
  "firebreathing 0  4004 2000 0"
  "firebreathing 0  6006 2000 0"
  "firebreathing 0  8008 2000 0"
  "firebreathing 0 10010 2000 0"
  "firebreathing 3 4004 400 10"
  "firebreathing 3 5005 400 10"
  "firebreathing 3 6006 400 10"
  "firebreathing 3 7007 400 10"
  "firebreathing 5 4004 300 20"
  "firebreathing 5 5005 300 20"
  "firebreathing 5 6006 300 20"
  "firebreathing 5 7007 300 20"
  # Cipher overnight ENTRY set (no exhaustive keep table yet).
  "cipher 0 4004 2000 0"
  "cipher 0 6006 2000 0"
  "cipher 0 8008 2000 0"
  "cipher 0 10010 2000 0"
  "cipher 3 4004 400 10"
  "cipher 3 5005 400 10"
  "cipher 3 6006 400 10"
  "cipher 3 7007 400 10"
  "cipher 5 4004 300 20"
  "cipher 5 5005 300 20"
  "cipher 5 6006 300 20"
  "cipher 5 7007 300 20"
  # Cipher unlimited backstop: see the regression block for the screen. d3 16 s, d5 15 s for two games.
  "cipher 3 30057   2 0"
  "cipher 5 30021   2 0"
  # Panglacial Ramp overnight ENTRY set (no exhaustive keep table yet).
  "panglacial 0 4004 2000 0"
  "panglacial 0 6006 2000 0"
  "panglacial 0 8008 2000 0"
  "panglacial 0 10010 2000 0"
  "panglacial 3 4004 100 10"
  "panglacial 3 5005 100 10"
  "panglacial 3 6006 100 10"
  "panglacial 3 7007 100 10"
  "panglacial 5 4004 100 20"
  "panglacial 5 5005 100 20"
  "panglacial 5 6006 100 20"
  "panglacial 5 7007 100 20"
  # Shrines overnight ENTRY set (no exhaustive keep table yet).
  "shrines 0 4004 2000 0"
  "shrines 0 6006 2000 0"
  "shrines 0 8008 2000 0"
  "shrines 0 10010 2000 0"
  "shrines 3 4004 100 10"
  "shrines 3 5005 100 10"
  "shrines 3 6006 100 10"
  "shrines 3 7007 100 10"
  "shrines 5 4004 100 20"
  "shrines 5 5005 100 20"
  "shrines 5 6006 100 20"
  "shrines 5 7007 100 20"
  # Panglacial Ramp unlimited backstop: see the regression block for the screen.
  "panglacial 3 30121   2 0"
  "panglacial 5 30121   2 0"
  # Shrines unlimited backstop (2026-12-28): 13 two-game blocks screened (30001..30241 step 20, d3 + d5, abandon_units 2e6). About a See REGRESSION_CASES.
  "shrines 3 30241   1 0"
  "shrines 5 30241   1 0"
  # breaching: kitty-shaped 4-seed sweep at 2x gate budgets. Probed at the ACTUAL overnight
  # budgets 2026-09-03: d3 b20 ~0.43 s/game, d5 b40 ~0.60 s/game (the deck's search plateaus at
  # d3, so 2x budget costs almost nothing over the gates) => ~2.1 core-hours added. Counts obey
  # the seed-spacing rule (1000/500 < 1001).
  "breaching 0  4004 2000 0"
  "breaching 0  6006 2000 0"
  "breaching 0  8008 2000 0"
  "breaching 0 10010 2000 0"
  "breaching  3  4004   325 10"
  "breaching  5  4004  1425 20"
  "breaching  5  5005  1425 20"
  "breaching  5  6006  1425 20"
  "breaching  5  7007  1425 20"
  # critter: breaching-shaped 4-seed sweep at 2x gate budgets (~1.5 core-hours at the probe rates).
  "critter 0  4004 2000 0"
  "critter 0  6006 2000 0"
  "critter 0  8008 2000 0"
  "critter 0 10010 2000 0"
  "critter    3  4004   325 10"
  "critter    5  4004  1425 80"
  "critter    5  5005  1425 80"
  "critter    5  6006  1425 80"
  "critter    5  7007  1425 80"
  # lhc: LifegainHeliodCombo (see the SMOKE block) -- the overnight FULL set (2026-10-29, just before its
  # keep-table adoption, accepted with the table ABSENT): d0 4x2000, one d3 b10 sanity row, d5 4x500 b20 (the
  # shipped play setting; above Hinata's 4x425 floor, ~0.4 s/game at d5 b20 in the 2026-10-29 held-out A/B).
  "lhc 0  4004 2000 0"
  "lhc 0  6006 2000 0"
  "lhc 0  8008 2000 0"
  "lhc 0 10010 2000 0"
  "lhc        3  4004   125 10"
  "lhc        5  4004   500 20"
  "lhc        5  5005   500 20"
  "lhc        5  6006   500 20"
  "lhc        5  7007   500 20"
  # clerics: lhc's overnight ENTRY set.
  "clerics 0  4004 2000 0"
  "clerics 0  6006 2000 0"
  "clerics 0  8008 2000 0"
  "clerics 0 10010 2000 0"
  "clerics    3  4004   125 10"
  "clerics    5  4004   500 30"
  "clerics    5  5005   500 30"
  "clerics    5  6006   500 30"
  "clerics    5  7007   500 30"
  # melira: restored 2026-09-08 (see the SMOKE block). The four-seed d3/d5 sweep that was
  # ~7.5 CPU-hours from one deck now projects to ~25 core-minutes.
  "melira 0 4004 2000 0"
  "melira 0 6006 2000 0"
  "melira 0 8008 2000 0"
  "melira 0 10010 2000 0"
  "melira     3  4004    75 10"
  "melira     5  4004   425 120"
  "melira     5  5005   425 120"
  "melira     5  6006   425 120"
  "melira     5  7007   425 120"
  # angels: ADDED 2026-09-18 (see the SMOKE block). Full kitty/critter overnight shape -- it
  # projects to ~11 core-minutes against an 8 h tier budget, so there is nothing to trim for.
  "angels 0  4004 2000 0"
  "angels 0  6006 2000 0"
  "angels 0  8008 2000 0"
  "angels 0 10010 2000 0"
  "angels     3  4004   325 10"
  "angels     5  4004  1425 20"
  "angels     5  5005  1425 20"
  "angels     5  6006  1425 20"
  "angels     5  7007  1425 20"
  # pirates (added 2026-09-27, USER: "Pirates should be added at all regression test tiers ... As
  # long as it is fast enough"): the angels/minotaur shape -- d0 2000 on the 2002-spaced bases, d3 1000
  # at b20, d5 500 at b40. Measured ~0.7 s/game d3b10 and ~1.3 s/game d5b20 in the gate tiers; this
  # block is a few core-hours, well inside the shared 8 h makespan.
  "pirates 0  4004 2000 0"
  "pirates 0  6006 2000 0"
  "pirates 0  8008 2000 0"
  "pirates 0 10010 2000 0"
  "pirates    3  4004   325 10"
  "pirates    5  4004  1425 20"
  "pirates    5  5005  1425 20"
  "pirates    5  6006  1425 20"
  "pirates    5  7007  1425 20"
  # selesnyav2: see the SMOKE block. The overnight FULL set (regression-testing skill, "Sizing a deck's
  # overnight rows"), expanded 2026-10-22 just before the keep table + value sidecar were adopted and
  # re-baselined with both ABSENT first: the original list's (= angels/pirates') standard shape (d0 4x2000, d3 4x1000 b20,
  # d5 4x500 b40) and 2hg d5 4x170 b40 (~1/3 of the d5 sample, galadriel2hg's full shape). Entered at the
  # ENTRY set (d3 4x400 b10, d5 4x300 b20, 2hg 4x100 b20).
  "selesnyav2 0  4004 2000 0"
  "selesnyav2 0  6006 2000 0"
  "selesnyav2 0  8008 2000 0"
  "selesnyav2 0 10010 2000 0"
  "selesnyav2 3  4004   325 10"
  "selesnyav2 5  4004  1425 20"
  "selesnyav2 5  5005  1425 20"
  "selesnyav2 5  6006  1425 20"
  "selesnyav2 5  7007  1425 20"
  "selesnyav22hg 5  4004   175 20"
  "selesnyav22hg 5  5005   175 20"
  "selesnyav22hg 5  6006   175 20"
  "selesnyav22hg 5  7007   175 20"
  # soldiers: see the SMOKE block. Full angels/pirates overnight shape (~1.9 core-h at the measured
  # 0.94 s/game d3 b20 and 1.49 s/game d5 b40).
  "soldiers 0  4004 2000 0"
  "soldiers 0  6006 2000 0"
  "soldiers 0  8008 2000 0"
  "soldiers 0 10010 2000 0"
  "soldiers   3  4004   325 10"
  "soldiers   5  4004  1425 30"
  "soldiers   5  5005  1425 30"
  "soldiers   5  6006  1425 30"
  "soldiers   5  7007  1425 30"
  # pd: see the SMOKE block. RESIZED at the keep-table adoption (2026-10-12; regression-testing skill, "Sizing
  # a deck's overnight rows"; USER: resize to fix NOTABLY undersized rows, but keep a performance benefit from
  # the artifacts): d3 4x200 b20, d5 4x125 b40 (was the ledger's 4x100 / 4x75 -- 700 searched games, 1/4 of
  # the entry set). Measured on one box 2026-10-12: the keep table halves PD's per-game cost (d3 1045 -> 506
  # ms, d5 1493 -> 706 ms), so these rows (1300 searched games) cost ~0.78x of the old rows WITHOUT the table.
  # The standard full shape (4x1000 / 4x500) would have been 3.24x.
  "pd 0  4004 2000 0"
  "pd 0  6006 2000 0"
  "pd 0  8008 2000 0"
  "pd 0 10010 2000 0"
  "pd         3  4004    75 10"
  "pd         5  4004   425 20"
  "pd         5  5005   425 20"
  "pd         5  6006   425 20"
  "pd         5  7007   425 20"
  # bruna: RESTORED 2026-10-09, see the SMOKE block. ENTRY SET (regression-testing skill, "Sizing a deck's
  # overnight rows"): Hinata's shape until Bruna's keep table is adopted. The rows restored on 10-09 were
  # the pre-removal standard shape (d3 4x1000 b20, d5 4x500 b40) -- 6,000 searched games against
  # Hinata's 2,800, at twice the budget -- and made Bruna 28.6% of the 2026-10-10 overnight tier (6.56 of
  # 22.9 worker-h). Without a keep table every mulligan game first plays out each candidate bottom as a
  # full game (68.7% of search units at d5 b20, analysis-Bruna.md "Slow games"), so this is the deck at
  # its most expensive. EXPAND when the keep table lands, BEFORE adopting it: size the full set by
  # measured per-game cost, run + accept Bruna's overnight rows with the profile ABSENT (--deck=bruna),
  # then adopt and measure the adoption on the full set.
  # 2026-10-28: keep table ADOPTED. The rows above already met the keep-table floor (d5 4x500 b20 >= Hinata's
  # 4x425; d3 125 = Hinata's), so they were accepted as they stand with the profile absent, then with it.
  # Per-game units fell 3.8-5.3x on these rows (d5 ~87-106k -> ~20k), so a later expansion is cheap.
  "bruna 0 4004 2000 0"
  "bruna 0 6006 2000 0"
  "bruna 0 8008 2000 0"
  "bruna 0 10010 2000 0"
  "bruna      3  4004   125 10"
  "bruna      5  4004   500 20"
  "bruna      5  5005   500 20"
  "bruna      5  6006   500 20"
  "bruna      5  7007   500 20"
  # edf: see the SMOKE block. Kept on the ENTRY SET (Hinata's shape) at its keep-table adoption (2026-10-21):
  # at 6.2 s/game (d5 b20) it is the 2nd-costliest deck in the suite, and a heavy deck stays near Hinata's shape.
  "edf 0 4004 2000 0"
  "edf 0 6006 2000 0"
  "edf 0 8008 2000 0"
  "edf 0 10010 2000 0"
  "edf        3  4004   125 10"
  "edf        5  4004   675 20"
  "edf        5  5005   675 20"
  "edf        5  6006   675 20"
  "edf        5  7007   675 20"
  # giants (added 2026-09-27 with its baseline, USER: "Giants too." -- it was in smoke + regression
  # only): the angels/pirates shape. Gate-tier rates 0.4-0.5 s/game d3 b10 and 0.7-1.1 s/game d5 b20
  # with no game over 30 s (pre value leaf; the adopted leaf runs at 0.14x), so ~2 core-h at most.
  "giants 0  4004 2000 0"
  "giants 0  6006 2000 0"
  "giants 0  8008 2000 0"
  "giants 0 10010 2000 0"
  "giants     3  4004   325 10"
  "giants     5  4004  1425 20"
  "giants     5  5005  1425 20"
  "giants     5  6006  1425 20"
  "giants     5  7007  1425 20"
  # 2HG gate, deep tier (user request 2026-09-04): the six 2HG-relevant decks at DEFAULT
  # SETTINGS -- depth-5 rows drop the depth key so each deck's value_play block owns the play
  # depth (fivecolour runs d6), at the SAME per-deck overnight d5 budget as the deck's own rows.
  # Counts at ~1/3 of each deck's own d5 sample: the 2HG gate is a digest tripwire plus a real
  # deep-search 2HG behaviour sample, not a statistics tier (~55 min ST added, pools inside the
  # existing makespan). Seed spacing rule holds (all counts < the 1001 base spacing).
  "hinata2hg  5  4004   100 30"
  "hinata2hg  5  5005   100 30"
  "hinata2hg  5  6006   100 30"
  "hinata2hg  5  7007   100 30"
  "cmcburn2hg 5 4004 100 20"
  "cmcburn2hg 5 5005 100 20"
  "cmcburn2hg 5 6006 100 20"
  "cmcburn2hg 5 7007 100 20"
  "beasts2hg 5 4004 100 30"
  "beasts2hg 5 5005 100 30"
  "beasts2hg 5 6006 100 30"
  "beasts2hg 5 7007 100 30"
  "antilife2hg 5  4004   300 20"
  "antilife2hg 5  5005   300 20"
  "antilife2hg 5  6006   300 20"
  "antilife2hg 5  7007   300 20"
  "minotaur2hg 5  4004   150 20"
  "minotaur2hg 5  5005   150 20"
  "minotaur2hg 5  6006   150 20"
  "minotaur2hg 5  7007   150 20"
  "goblins2hg 5  4004   300 60"
  "goblins2hg 5  5005   300 60"
  "goblins2hg 5  6006   300 60"
  "goblins2hg 5  7007   300 60"
  "knights2hg 5  4004   300 20"
  "knights2hg 5  5005   300 20"
  "knights2hg 5  6006   300 20"
  "knights2hg 5  7007   300 20"
  "whiteknights2hg 5  4004   300 20"
  "whiteknights2hg 5  5005   300 20"
  "whiteknights2hg 5  6006   300 20"
  "whiteknights2hg 5  7007   300 20"
  "fivecolour2hg 5  4004   100 40"
  "fivecolour2hg 5  5005   100 40"
  "fivecolour2hg 5  6006   100 40"
  "fivecolour2hg 5  7007   100 40"
  "fluctuator2hg 5  4004    100 40"
  "fluctuator2hg 5  5005    100 40"
  "fluctuator2hg 5  6006    100 40"
  "fluctuator2hg 5  7007    100 40"
  # angels2hg: minotaur2hg's exact shape -- 150 games against the deck's own 500-game d5 rows,
  # at the same b40. This is the tier that actually exercises Righteous Valkyrie's anthem under
  # a 37-life threshold over a full game, rather than just tripping a digest. ~1 core-min.
  "angels2hg  5  4004   150 20"
  "angels2hg  5  5005   150 20"
  "angels2hg  5  6006   150 20"
  "angels2hg  5  7007   150 20"
  "firebreathing2hg 5 4004 50 20"
  "firebreathing2hg 5 5005 50 20"
  "firebreathing2hg 5 6006 50 20"
  "firebreathing2hg 5 7007 50 20"
  "cipher2hg 5 4004 50 20"
  "cipher2hg 5 5005 50 20"
  "cipher2hg 5 6006 50 20"
  "cipher2hg 5 7007 50 20"
  "panglacial2hg 5 4004 20 20"
  "panglacial2hg 5 5005 20 20"
  "panglacial2hg 5 6006 20 20"
  "panglacial2hg 5 7007 20 20"
  "shrines2hg 5 4004 20 20"
  "shrines2hg 5 5005 20 20"
  "shrines2hg 5 6006 20 20"
  "shrines2hg 5 7007 20 20"
  # pirates2hg: angels2hg's shape (150 against the deck's own 500-game d5 rows, b40).
  "pirates2hg 5  4004   150 20"
  "pirates2hg 5  5005   150 20"
  "pirates2hg 5  6006   150 20"
  "pirates2hg 5  7007   150 20"
  # pd2hg: 50 against the deck's own 125-game d5 rows, b40 (it reads heads/life -- see the pd SMOKE block).
  # Unchanged at the 2026-10-12 resize: ~1/3-2/3 of the d5 rows, as for the other 2HG decks.
  "pd2hg      5  4004    100 20"
  "pd2hg      5  5005    100 20"
  "pd2hg      5  6006    100 20"
  "pd2hg      5  7007    100 20"
  # fluctuator: breaching-shaped 4-seed sweep at 2x gate budgets. Probed at the ACTUAL overnight
  # budgets 2026-09-05: d3 b20 ~2.78 s/game, d5 b40 ~4.29 s/game, NO game over 30 s at either
  # => ~2.7 core-hours added, breaching's bracket. Counts obey the seed-spacing rule
  # (500/250 < 1001, 2000 < 2002).
  "fluctuator 0  4004 2000 0"
  "fluctuator 0  6006 2000 0"
  "fluctuator 0  8008 2000 0"
  "fluctuator 0 10010 2000 0"
  "fluctuator 3  4004   175 10"
  "fluctuator 5  4004   700 40"
  "fluctuator 5  5005   700 40"
  "fluctuator 5  6006   700 40"
  "fluctuator 5  7007   700 40"
  # snow: see the SMOKE block. This is the tier with room -- the whole Snow block is ~5,400 core-s
  # (1.5 core-h, doubling the bare-probe figure for --lookahead-bottoming as the smoke block
  # explains), i.e. ~170 s of makespan on 32 cores against an 8 h budget, so the deck gets its real
  # coverage here rather than in the two fast gates. These keys were left WITHOUT ground truth
  # (pending a Snow value leaf that was later stopped); baselined 2026-09-27 alongside fungus/giants,
  # per the user's "I never wanted to have things partly added."
  # Measured at these exact counts and seeds (bare probe, so ~2x in the tier):
  # d3 b10 1.756-2.445 s/game, d5 b20 2.786-4.376, worst single game 98.4 s (ovn_d5_s4004). Budgets
  # stay at the GATE levels (10/20) rather than the tier's usual 20/40 -- Snow's tail is
  # budget-driven (the d3/d5 b200 cells in the ledger reach 5-15 MINUTES per game), and this deck is
  # where a doubled budget stops being free.
  "snow 0 4004 1000 0"
  "snow       3  4004    50 10"
  "snow       5  4004   425 20"
  "snow       5  5005   425 20"
  "snow       5  6006   425 20"
  "snow       5  7007   425 20"
  # landfall: see the SMOKE block. A SMALLER-than-entry set (USER 2026-10-16: d3 4x250, d5 4x150 where
  # Hinata's entry shape is 400/300); it expands to the FULL set just before a keep table is adopted
  # (regression-testing.md "Sizing a deck's overnight rows").
  "landfall 0 4004 2000 0"
  "landfall 0 6006 2000 0"
  "landfall 0 8008 2000 0"
  "landfall 0 10010 2000 0"
  "landfall   3  4004    75 10"
  "landfall   5  4004   425 20"
  "landfall   5  5005   425 20"
  "landfall   5  6006   425 20"
  "landfall   5  7007   425 20"
  # galadriel: see the SMOKE block. Landfall's smaller-than-entry set until the keep table (expand then).
  "galadriel 0 4004 2000 0"
  "galadriel 0 6006 2000 0"
  "galadriel 0 8008 2000 0"
  "galadriel 0 10010 2000 0"
  "galadriel  3  4004   325 10"
  "galadriel  5  4004  1425 20"
  "galadriel  5  5005  1425 20"
  "galadriel  5  6006  1425 20"
  "galadriel  5  7007  1425 20"
  "galadriel2hg 5  4004   175 20"
  "galadriel2hg 5  5005   175 20"
  "galadriel2hg 5  6006   175 20"
  "galadriel2hg 5  7007   175 20"
  # niv: see the SMOKE block. FULL set at the keep-table adoption (2026-10-24), resized from Landfall's
  # smaller-than-entry set (4x250 b10 / 4x150 b20 / 2hg 4x50) to HINATA'S shape, not the standard one: Niv
  # is a heavy deck (regression-testing.md "Sizing a deck's overnight rows"). Measured table-ABSENT on this
  # set 2026-10-24 (PGO, thread-wall under host contention): ~1.6 s/game at d3, ~2.3 s/game at d5, ~2.6 s at
  # 2hg d5 -- 1.8 worker-h. Accepted table-ABSENT first (every pre-existing game identical), then the adoption.
  "niv 0 4004 2000 0"
  "niv 0 6006 2000 0"
  "niv 0 8008 2000 0"
  "niv 0 10010 2000 0"
  "niv        3  4004   125 10"
  "niv        5  4004   525 20"
  "niv        5  5005   525 20"
  "niv        5  6006   525 20"
  "niv        5  7007   525 20"
  "niv2hg     5  4004   100 20"
  "niv2hg     5  5005   100 20"
  "niv2hg     5  6006   100 20"
  "niv2hg     5  7007   100 20"
  # colossus: see the SMOKE block. FULL set (standard shape) since the 2026-10-19 keep-table adoption,
  # resized from the ENTRY set (4x400 b10 / 4x300 b20) and accepted table-ABSENT first (regression-testing.md
  # "Sizing a deck's overnight rows"). ~7 ms/game in the regression tier vs galadriel's 79 on this shape.
  "colossus 0 4004 2000 0"
  "colossus 0 6006 2000 0"
  "colossus 0 8008 2000 0"
  "colossus 0 10010 2000 0"
  "colossus   3  4004   325 10"
  "colossus   5  4004  1425 20"
  "colossus   5  5005  1425 20"
  "colossus   5  6006  1425 20"
  "colossus   5  7007  1425 20"
  # vampires: see the SMOKE block. The FULL set (2026-10-21, just before the keep table's adoption; resized
  # rows accepted with the table ABSENT first): the standard shape, 2HG at 150 x b40 (pirates / minotaur).
  # With the table a game costs ~0.1x Hinata's (regression d5 b20: 121 ms/game, 2HG 348), so the set is
  # ~0.5 worker-h, ~2% of a full overnight tier.
  "vampires 0 4004 2000 0"
  "vampires 0 6006 2000 0"
  "vampires 0 8008 2000 0"
  "vampires 0 10010 2000 0"
  "vampires   3  4004   325 10"
  "vampires   5  4004  1425 20"
  "vampires   5  5005  1425 20"
  "vampires   5  6006  1425 20"
  "vampires   5  7007  1425 20"
  "vampires2hg 5  4004   150 20"
  "vampires2hg 5  5005   150 20"
  "vampires2hg 5  6006   150 20"
  "vampires2hg 5  7007   150 20"
  # alchemist: see the SMOKE block. SIZED by measured cost (USER 2026-10-22: "reasonably sized for the current deck
  # speed"): with the keep table + leafless sidecar it runs ~0.6x Hinata per game (pooled smoke, d3 b10 954 vs 1556 ms,
  # d5 b20 1512 vs 2549), so it keeps Hinata's heavy-deck shape (4x400 b10 / 4x300 b20), like Bruna and EDF; ~6-7% of the tier.
  "alchemist 0 4004 2000 0"
  "alchemist 0 6006 2000 0"
  "alchemist 0 8008 2000 0"
  "alchemist 0 10010 2000 0"
  "alchemist  3  4004   125 10"
  "alchemist  5  4004   600 20"
  "alchemist  5  5005   600 20"
  "alchemist  5  6006   600 20"
  "alchemist  5  7007   600 20"
  # elementals: see the SMOKE block. Overnight ENTRY set until the keep table (expand then).
  "elementals 0 4004 2000 0"
  "elementals 0 6006 2000 0"
  "elementals 0 8008 2000 0"
  "elementals 0 10010 2000 0"
  "elementals 3  4004   125 10"
  "elementals 5  4004   525 20"
  "elementals 5  5005   525 20"
  "elementals 5  6006   525 20"
  "elementals 5  7007   525 20"
  # Midrange Burn: FULL set after the keep-table adoption. The measured post-table
  # regression rows are inexpensive enough for the standard 4x1000 d3 / 4x500 d5
  # shape at this deck's play budgets, with 2HG at about one third of d5.
  "midrangeburn     0  4004 2000 0"
  "midrangeburn     0  6006 2000 0"
  "midrangeburn     0  8008 2000 0"
  "midrangeburn     0 10010 2000 0"
  "midrangeburn     3  4004 1000 10"
  "midrangeburn     3  5005 1000 10"
  "midrangeburn     3  6006 1000 10"
  "midrangeburn     3  7007 1000 10"
  "midrangeburn     5  4004  500 20"
  "midrangeburn     5  5005  500 20"
  "midrangeburn     5  6006  500 20"
  "midrangeburn     5  7007  500 20"
  "midrangeburn2hg  5  4004  170 20"
  "midrangeburn2hg  5  5005  170 20"
  "midrangeburn2hg  5  6006  170 20"
  "midrangeburn2hg  5  7007  170 20"
  # 1 Drop Burn: the overnight FULL set (2026-11-19, just before its keep-table adoption, accepted with the table
  # ABSENT first): Midrange Burn's shape at the same play budgets -- d0 4x2000, d3 4x1000 b10, d5 4x500 b20, 2HG
  # 4x170 b20. Entered 2026-11-17 at the ENTRY set (d3 4x400, d5 4x300, 2HG 2x100). Sized from the post-table
  # regression rows (mullgen validation, PGO): d3 ~0.21 s/game, d5 ~0.34 s/game, 2HG ~2.0 s/game thread-wall,
  # ~1/15-1/20 of the table-absent cost, so the full set projects to ~0.8 worker-h.
  "onedropburn      0  4004 2000 0"
  "onedropburn      0  6006 2000 0"
  "onedropburn      0  8008 2000 0"
  "onedropburn      0 10010 2000 0"
  "onedropburn      3  4004 1000 10"
  "onedropburn      3  5005 1000 10"
  "onedropburn      3  6006 1000 10"
  "onedropburn      3  7007 1000 10"
  "onedropburn      5  4004  500 20"
  "onedropburn      5  5005  500 20"
  "onedropburn      5  6006  500 20"
  "onedropburn      5  7007  500 20"
  "onedropburn2hg   5  4004  170 20"
  "onedropburn2hg   5  5005  170 20"
  "onedropburn2hg   5  6006  170 20"
  "onedropburn2hg   5  7007  170 20"
  # Modern RW Burn: pre-keep-table overnight ENTRY set.
  "modernrwburn     0  4004 2000 0"
  "modernrwburn     0  6006 2000 0"
  "modernrwburn     0  8008 2000 0"
  "modernrwburn     0 10010 2000 0"
  "modernrwburn     3  4004  400 10"
  "modernrwburn     3  5005  400 10"
  "modernrwburn     3  6006  400 10"
  "modernrwburn     3  7007  400 10"
  "modernrwburn     5  4004  425 20"
  "modernrwburn     5  5005  425 20"
  "modernrwburn     5  6006  425 20"
  "modernrwburn     5  7007  425 20"
  "modernrwburn2hg  5  4004  100 20"
  "modernrwburn2hg  5  5005  100 20"
  "modernrwburn2hg  5  6006  100 20"
  "modernrwburn2hg  5  7007  100 20"
  # Creature Burn: pre-keep-table overnight ENTRY set (d0 4x2000, d3 4x400 b10, d5 4x300 b20, 2HG 4x100 b20);
  # expands to the FULL set just before its keep-table adoption (regression-testing.md).
  "creatureburn     0  4004 2000 0"
  "creatureburn     0  6006 2000 0"
  "creatureburn     0  8008 2000 0"
  "creatureburn     0 10010 2000 0"
  "creatureburn     3  4004  400 10"
  "creatureburn     3  5005  400 10"
  "creatureburn     3  6006  400 10"
  "creatureburn     3  7007  400 10"
  "creatureburn     5  4004  300 20"
  "creatureburn     5  5005  300 20"
  "creatureburn     5  6006  300 20"
  "creatureburn     5  7007  300 20"
  "creatureburn2hg  5  4004  100 20"
  "creatureburn2hg  5  5005  100 20"
  "creatureburn2hg  5  6006  100 20"
  "creatureburn2hg  5  7007  100 20"
  # Creatureless Burn: provisional pre-keep-table overnight entry set.
  "creaturelessburn     0  4004 2000 0"
  "creaturelessburn     0  6006 2000 0"
  "creaturelessburn     0  8008 2000 0"
  "creaturelessburn     0 10010 2000 0"
  "creaturelessburn     3  4004  400 10"
  "creaturelessburn     3  5005  400 10"
  "creaturelessburn     3  6006  400 10"
  "creaturelessburn     3  7007  400 10"
  "creaturelessburn     5  4004  425 20"
  "creaturelessburn     5  5005  425 20"
  "creaturelessburn     5  6006  425 20"
  "creaturelessburn     5  7007  425 20"
  "creaturelessburn2hg  5  4004  100 20"
  "creaturelessburn2hg  5  5005  100 20"
  "creaturelessburn2hg  5  6006  100 20"
  "creaturelessburn2hg  5  7007  100 20"
  # Merfolk: pre-keep-table overnight ENTRY set (Hinata's shape).
  "merfolk 0  4004 2000 0"
  "merfolk 0  6006 2000 0"
  "merfolk 0  8008 2000 0"
  "merfolk 0 10010 2000 0"
  "merfolk 3  4004  400 10"
  "merfolk 3  5005  400 10"
  "merfolk 3  6006  400 10"
  "merfolk 3  7007  400 10"
  "merfolk 5  4004  425 20"
  "merfolk 5  5005  425 20"
  "merfolk 5  6006  425 20"
  "merfolk 5  7007  425 20"
  # martyr: see the SMOKE block. Pre-keep-table overnight ENTRY set: one d3 b10 sanity row + d5 play rows (USER 2026-10-27).
  "martyr 0  4004 2000 0"
  "martyr 0  6006 2000 0"
  "martyr 0  8008 2000 0"
  "martyr 0 10010 2000 0"
  "martyr     3  4004  125 10"
  "martyr     5  4004  300 20"
  "martyr     5  5005  300 20"
  "martyr     5  6006  300 20"
  "martyr     5  7007  300 20"
  "martyr2hg  5  4004   75 20"
  "martyr2hg  5  5005   75 20"
  "martyr2hg  5  6006   75 20"
  "martyr2hg  5  7007   75 20"
  # redelem: keep-table FULL set; d5 play rows meet Hinata's 425-game floor at shipped b30 (d6/b30 sidecar, USER 2026-11-17).
  # No redelem2hg overnight rows: the deck reads no heads/opponents (see the smoke canary note).
  "redelem 0  4004 2000 0"
  "redelem 0  6006 2000 0"
  "redelem 0  8008 2000 0"
  "redelem 0 10010 2000 0"
  "redelem    3  4004  125 10"
  "redelem    5  4004  425 30"
  "redelem    5  5005  425 30"
  "redelem    5  6006  425 30"
  "redelem    5  7007  425 30"
  # Spirits: pre-keep-table overnight ENTRY set on the Merfolk template.
  "spirits 0  4004 2000 0"
  "spirits 0  6006 2000 0"
  "spirits 0  8008 2000 0"
  "spirits 0 10010 2000 0"
  "spirits 3  4004  400 10"
  "spirits 3  5005  400 10"
  "spirits 3  6006  400 10"
  "spirits 3  7007  400 10"
  "spirits 5  4004  425 20"
  "spirits 5  5005  425 20"
  "spirits 5  6006  425 20"
  "spirits 5  7007  425 20"
  # Merfolk Turns: the overnight FULL set (2026-11-20, just before its keep-table adoption, accepted with the
  # table ABSENT first): the standard shape -- d0 4x2000, one d3 b10 sanity row, d5 4x1425 b20 (the shipped
  # d5/b20 play setting). Entered at the ENTRY set (d3 125 b10, d5 4x300 b20). Sized from the 2026-11-20 held-out
  # adoption A/B (PGO, 24/24 busy): WITH the table d5 b20 costs ~1.15 s/game thread-wall, 0.30x the table-absent
  # search units, so the full set projects to ~1.9 worker-h (Hinata's d5 rows ~2.3). No 2HG overnight row: no
  # card scales with opponents (merfolkturns2hg is the smoke d3 canary only).
  "merfolkturns 0  4004 2000 0"
  "merfolkturns 0  6006 2000 0"
  "merfolkturns 0  8008 2000 0"
  "merfolkturns 0 10010 2000 0"
  "merfolkturns 3  4004  325 10"
  "merfolkturns 5  4004 1425 20"
  "merfolkturns 5  5005 1425 20"
  "merfolkturns 5  6006 1425 20"
  "merfolkturns 5  7007 1425 20"
  # Disjoint unlimited backstop: s30161 (three games) completed at both depths,
  # d3 19.7 and d5 4.3 core-s, no abandoned games.
  "merfolkturns 3 30161    3 0"
  "merfolkturns 5 30161    3 0"
  "treefolk 0 4004 2000 0"
  "treefolk 0 6006 2000 0"
  "treefolk 0 8008 2000 0"
  "treefolk 0 10010 2000 0"
  "treefolk 3 4004 125 10"
  "treefolk 5 4004 300 20"
  "treefolk 5 5005 300 20"
  "treefolk 5 6006 300 20"
  "treefolk 5 7007 300 20"
  "treefolk2hg 5 4004 40 20"
  # walls: overnight FULL set (2026-12-07, keep-table adoption): d5 play rows 300 -> 425 and walls2hg 75 -> 100
  # (Hinata's floor); d0 4x2000 and the one d3 b10 sanity row unchanged from the 2026-12-01 ENTRY set.
  "walls      0  4004 2000  0"
  "walls      0  6006 2000  0"
  "walls      0  8008 2000  0"
  "walls      0 10010 2000  0"
  "walls      3  4004  125 10"
  "walls      5  4004  425 20"
  "walls      5  5005  425 20"
  "walls      5  6006  425 20"
  "walls      5  7007  425 20"
  "walls2hg   5  4004  100 20"
  "walls2hg   5  5005  100 20"
  "walls2hg   5  6006  100 20"
  "walls2hg   5  7007  100 20"
  # blackdrain: overnight FULL set (2026-12-07, keep-table adoption): d5 play rows 300 -> 425 and blackdrain2hg
  # 75 -> 100 (Hinata's floor); d0 4x2000 and the one d3 b10 sanity row unchanged from the 2026-12-04 ENTRY set.
  "blackdrain    0  4004 2000  0"
  "blackdrain    0  6006 2000  0"
  "blackdrain    0  8008 2000  0"
  "blackdrain    0 10010 2000  0"
  "blackdrain    3  4004  125 10"
  "blackdrain    5  4004  425 20"
  "blackdrain    5  5005  425 20"
  "blackdrain    5  6006  425 20"
  "blackdrain    5  7007  425 20"
  "blackdrain2hg 5  4004  100 20"
  "blackdrain2hg 5  5005  100 20"
  "blackdrain2hg 5  6006  100 20"
  "blackdrain2hg 5  7007  100 20"
  # shades: overnight FULL set (2026-12-19, at the keep-table adoption; was the 2026-12-15 ENTRY set d5 4x300 and
  # shades2hg 4x75): d0 4x2000, one d3 b10 sanity row, d5 4x425 and shades2hg 4x100 (Hinata's play-row counts, the floor).
  "shades        0  4004 2000  0"
  "shades        0  6006 2000  0"
  "shades        0  8008 2000  0"
  "shades        0 10010 2000  0"
  "shades        3  4004  125 10"
  "shades        5  4004  425 20"
  "shades        5  5005  425 20"
  "shades        5  6006  425 20"
  "shades        5  7007  425 20"
  "shades2hg     5  4004  100 20"
  "shades2hg     5  5005  100 20"
  "shades2hg     5  6006  100 20"
  "shades2hg     5  7007  100 20"
  # greenstompy: overnight ENTRY set (2026-12-20; expands to the FULL set at the keep-table adoption): d0 4x2000, one
  # d3 b10 sanity row, d5 4x300.
  "greenstompy   0  4004 2000  0"
  "greenstompy   0  6006 2000  0"
  "greenstompy   0  8008 2000  0"
  "greenstompy   0 10010 2000  0"
  "greenstompy   3  4004  125 10"
  "greenstompy   5  4004  300 20"
  "greenstompy   5  5005  300 20"
  "greenstompy   5  6006  300 20"
  "greenstompy   5  7007  300 20"
  # recursion: overnight ENTRY set (2026-12-28; expands to the FULL set at the keep-table adoption): d0 4x2000, one
  # d3/b10 sanity row, d5/b20 4x300 (Hinata's shape).
  "recursion     0  4004 2000  0"
  "recursion     0  6006 2000  0"
  "recursion     0  8008 2000  0"
  "recursion     0 10010 2000  0"
  "recursion     3  4004  125 10"
  "recursion     5  4004  300 20"
  "recursion     5  5005  300 20"
  "recursion     5  6006  300 20"
  "recursion     5  7007  300 20"
  # Grozoth: pre-keep-table ENTRY set. Expand after its keep table is adopted.
  "grozoth       0  4004 2000  0"
  "grozoth       0  6006 2000  0"
  "grozoth       0  8008 2000  0"
  "grozoth       0 10010 2000  0"
  "grozoth       3  4004    5 10"
  "grozoth       5  4004   15 20"
  "grozoth       5  5005   15 20"
  "grozoth       5  6006   15 20"
  "grozoth       5  7007   15 20"
  # Last Stand: pre-keep-table ENTRY set. Expand after a keep table is adopted.
  "laststand     0  4004 2000  0"
  "laststand     0  6006 2000  0"
  "laststand     0  8008 2000  0"
  "laststand     0 10010 2000  0"
  "laststand     3  4004    5 10"
  "laststand     5  4004   15 20"
  "laststand     5  5005   15 20"
  "laststand     5  6006   15 20"
  "laststand     5  7007   15 20"
  # Walls unlimited backstop (2026-12-01): block 30151 from the same screen (d3 17.3 s / 335K units, d5 15.5 s /
  # 314K units for 5 games, slowest game 9.3 s). Disjoint from the regression block (30071).
  "walls            3 30151   5 0"
  "walls            5 30151   5 0"
  # Black Drain unlimited backstop (2026-12-04): block 30081 from the same screen (d3 0.56 s / 16K units, d5
  # 0.82 s / 25K units for 5 games). Disjoint from the regression block (30091).
  "blackdrain       3 30081   5 0"
  "blackdrain       5 30081   5 0"
  # Shades unlimited backstop (2026-12-15): block 30091 from the same screen (d3 28.3 s / 126K units, slowest 7.9 s;
  # d5 44.8 s / 242K units, slowest 22.3 s -- the screen had no second d5 block under ~15 s, and 30091 is the cheapest
  # d5 block that finished every game). Disjoint from the regression blocks (30081 / 30041).
  "shades           3 30091   5 0"
  "shades           5 30091   5 0"
  # Green Stompy unlimited backstop (2026-12-20): block 30016, screened as its own 5-game block (d3 4.9 s / 25K units,
  # d5 5.5 s / 39K units for 5 games, no game over 5 s). Disjoint from the regression block (30001..30005).
  "greenstompy      3 30016   5 0"
  "greenstompy      5 30016   5 0"
  # Recursion unlimited backstop: see the REGRESSION block (screen 2026-12-28). 30031 gi0 (d3 23k units / 6 s, d5
  # under 5 s) and 30011 gi0 (d3 295k / 90 s, d5 198k / 78 s contended wall; the only other gi0 that finishes at both
  # depths) at both depths.
  "recursion        3 30031   1 0"
  "recursion        5 30031   1 0"
  "recursion        3 30011   1 0"
  "recursion        5 30011   1 0"
)
