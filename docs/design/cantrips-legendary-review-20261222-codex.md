# Cantrips Ring: read-only legendary review

Codex root review, 2026-12-22. The historical findings below were repaired by
source2f644fe9f+767584636, integrated as d66e6f8d8+7cbda1aae. Exact final private
focused35cases/1571assertions and CLI5groups pass, including Galadriel snapshot
before source-removing legend SBAs. No pending private fix remains. Combined
full units/regression and Stage5 remain required. Line numbers below describe
the old integration draft and have moved.

The Ring grants a live battlefield supertype. It does not change copiable values,
and the designation does not travel to a new object. Use the live predicate for
permanents; retain printed/copied-card reads for library/hand/graveyard cards and
copy-entrant characteristics. Do not globally replace every Legendary test.

Confirmed live readers still using a printed-only predicate in the reviewed draft:

- `SpellEffects.h`, RefreshStoriedLatch (~13455): the artifact/legendary/Saga union
  must count the Ring bearer exactly once. Test two other qualifying permanents
  plus a nonartifact, non-Saga Ring bearer.
- `TurnSolver.cpp`, EquipHostFoldKey (~29697): a bearer is not interchangeable with
  an ordinary same-name equipment host. The existing legendary refusal should use
  the live predicate. Other exact keys already include the new designation fields.
- `TurnSolver.cpp`, legend-keep action twin (~63322), LegendKeepTurnZonesOf
  (~112561), reanimation future-death legend collection (~112037), and
  UpkeepLegendUncoveredPending (~138884): these collect live legendary names.
- `TurnSolver.cpp`, UpkeepLegendBoundaryForTest (~140629): the survivor diagnostic
  should recognize a bearer; this is a test seam, not a game-choice defect itself.
- `DecisionProvider.h`, PutCreaturesFromLibraryPicks (~5142): collect battlefield
  names with a live test; candidate cards in the library remain printed-only.
- `DecisionProviders.cpp`, live battlefield legend collections at ~4890,8748,
  18893,28740,46437,47775,88083. Preserve the separate in-hand candidate tests.
  The last currently reads the database definition for a battlefield permanent;
  replacing it with effective card masks can also expose preexisting copy-identity
  differences, which should be checked rather than attributed blindly to the Ring.

Reviewed and should remain printed/copied:

- `main.cpp` copy-entrant warning (~9493), `SpellEffects.h` copy candidate filter
  (~16435): a copy of a nonlegendary bearer does not inherit its Ring legend status.
- Tutor nonlegendary card legality, Grey Havens graveyard-legend colors,
  `CardHasSupertypeNamed` (all current consumers are top/graveyard cards), and
  hand/library/cast-definition signature tests.
- Entry-time printed legend gates normally see a fresh object with no designation.
  Independent Ring temptation drains enforce the resulting legend rule themselves.

Existing safeguards observed:

- LegendKeepOldDominates already refuses `ring_bearer` and delayed blocker-sacrifice
  flags, so its age-only proof cannot erase a real Ring difference.
- Search base keys include progress, receipts, pending temptation contents and
  bearer/delayed-sacrifice identity; dominance refuses a pending temptation queue.
- Ring designation is kept separate from printed Card masks.

A separate ordering issue was reported: capture Galadriel's temptation triggers
before legend SBAs can remove their source. The final source snapshots before SBAs, and the
source-dies-to-legend focused test now passes. A nonlegendary Galadriel copy
chosen as bearer is a discriminating scenario. The final focused verdict is PASS; broader runtime stages remain root-owned.
