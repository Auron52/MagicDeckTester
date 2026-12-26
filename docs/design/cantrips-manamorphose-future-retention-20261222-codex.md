# Cantrips: future Manamorphose retention — executed quality loss

2026-12-22, ROOT Codex. User prioritizes free cantrips while preserving one
threat and three total mana. This constructed example already has three native
mana sources and Fiery Inscription deployed; it does not need a lethal-floor
exception. No new policy has been implemented or adopted.

## Actual paired result

Two separate processes of the SAME qualified Release binary, source
5bc27e0e274e851e462b6bb41055abadc60d021b, engineSHA
a5b2bbed46d25da5b2ea8441d5a8eec7386bd2eaec053bcae8366b68278d681a.
BucketsON, scry/reorderprunesOFF; only CANTRIPS_CANTRIP_PRUNE differs. Both d8,
budget0 (unbounded), maxturn6, identical staged cards/defaults/deck/no profile
sidecar. Board fixed insideT5main2; actualhost runs throughT6. BothnormalRC0;
no nonconv/fd-diverge labels. Stage OUTR/mm-future-retention-no-land-rescue.

| Selection | Actual outcome | Actual line |
|---|---|---|
| Full | winsT6, opponent0 | T5paidSleight retainsMM, trigger10→8; T6naturalOpt, paidMM+3paidOpts kill |
| Firm | no win byT6, opponent10 | Actual search passesT5, drawsMM T6, passes bothmains |

The fullwinningline uses the actual shared payer; it does not introduce
searched mana-allocation branches. Current provider ranks MM105 if payable
now,30 otherwise, versusOpt60. After T5Sleight all mana is spent, so the firm
selection excludes the future-useful MM despite its usual free-cantrip role.
The paired result establishes a quality loss under this prune. Direct paid
per-resolution fixture and a narrowly scoped next-untap repair are still
pending; do not treat source-derived local attribution as a completed fixture.

Three-FI/one-Talrand buffer after fourOpts prevents the earlier near-example's
actual extra-land rescue. All these effect/land names are native; Opt4/FI4/
Talrand1 across zones respect the list's nonland counts. This is a partial
constructed legal board, NOT a certified deal of the production60card list
(the basic filler differs). Earlier casts can establish opponent10 legally:
FI deployedbeforeT4, T4MM/Brainstorm/Ponder deal6, T5Probe/Preordain deal4;
Probe spends2life. OneIsland already paidPreordain; SteamVents may be tapped
for unused mana before combat, clearing that pool beforemain2.

## Reproduction shape

Use the Cantrips deck for provider selection, the source's cards.json/defaults
and no sidecar in an isolated staging directory. Add log_out perarm. The exact
shared board and independent-process flags are:

```json
{
  "turn": 5,
  "resume_at": "main2",
  "active_life": 18,
  "opponent_life": 10,
  "lands_played_this_turn": 0,
  "battlefield": [
    {
      "name": "Fiery Inscription"
    },
    {
      "name": "Island",
      "tapped": true
    },
    {
      "name": "Island",
      "tapped": false
    },
    {
      "name": "Steam Vents",
      "tapped": true
    }
  ],
  "hand": [
    "Sleight of Hand"
  ],
  "graveyard": [
    "Manamorphose",
    "Brainstorm",
    "Ponder",
    "Gitaxian Probe",
    "Preordain"
  ],
  "library_top": [
    "Manamorphose",
    "Opt",
    "Opt",
    "Opt",
    "Opt",
    "Fiery Inscription",
    "Fiery Inscription",
    "Fiery Inscription",
    "Talrand, Sky Summoner"
  ],
  "library_filler": "Island",
  "library_size": 20,
  "depth": 8,
  "budget_ms": 0,
  "max_turns": 6,
  "seed": 1,
  "env": {
    "MTG_CANTRIPS_BUCKETS": "1",
    "MTG_CANTRIPS_CANTRIP_PRUNE": "0 or 1 (separate process)",
    "MTG_CANTRIPS_SCRY_PRUNE": "0",
    "MTG_CANTRIPS_REORDER_PRUNE": "0"
  }
}
```

Wrapper195669/session62146, completion1148 normal0, separate2htimer1149
explicitlyterminated aftercompletion. First fullarm engine195686 was CPUactive;
there was no timeout/cancellation. Receipt pins configs, runtime inputs, logs
and traces. Neitherarm is a whole-deck aggregate or PGO timing measurement.

## Initially refuted hypothesis

OUTR/mm-future-retention initially omitted the four-card payoff buffer. Both
arms wonT6: passT5/naturallydrawMM, castMM+3Opts, bottomfourthOpt to drawIsland,
playIsland, castheldSleight for lethal. That run is preserved as
INITIAL_SLOWDOWN_HYPOTHESIS_REFUTED_BY_ACTUAL_LAND_RESCUE; it is not a regression.

## Next repair and limits

ROOT requested a bounded independent read-only review of promoting MM to105
only when no current mana remains and actual own native lands can pay it after
untap. Preserve the current last-U Opt chain when it can still win this turn;
do not infer future payability from raw3mana, ignore color/filters, add a mana
search axis, or claim global dominance. Exact current/future payment plus
negative/positive paid-host fixtures and actual same-source replay are needed.

Qualified source3ef's two Bolt fixes do not change this MM ranking path, but
this paired engine run was source5bc; source3ef replay is still owed. Current
clone3ef/test8f remains frozen through its freshfullcore build/verifier. Private
5bc/test93 remains frozen for currentPGO/fullunits. OriginalRing4strict-floor
assertionfailures stayopen; all_checks_passed=false. No suite accept/rebaseline,
default adoption, final profile or convergence claim follows.

Fresh full-core confirmation,19:21UTC: the exact same constructed scenario was
replayed on independently built source3ef, immutable engineSHA
`640f64e0fce7b7659f5e6aaf1dc4a39c998a1f3ba233b4b251e02d75f05f2a41`.
Both arms exited normally0: full wins6, firm unwonby6. No nonconv/fd-diverge
labels. `OUTR/mm-future-retention-source3ef/receipt.json` pins its own identical
card/default/deck bytes and scenario inputs; only the cantrip-prune arm differs.
Full logSHA `ccb4723e052b7e61dd2b1051dc1d74884e591e363fc22975a40a6d0846f30361`,
firm `a490edb5e89f401218df8348c27f317d34deaaf93a8f8356e18bdc9ae728365a`.
Source3ef's Bolt repairs do not eliminate the MM quality loss. No repair has
been applied or adopted by this confirmation.

Repair confirmed19:30UTC, isolated provider commit051997ec7/source662:
existing current-payable MM105 is unchanged. Otherwise cache a current generic1
query; only when that fails, clear expiring floating mana in a scratch copy,
project existing native-land untap (including skip-untap/pending-tap), and query
MM's actual hybrid bill. No held/drawn land or upfront MM rebate is invented.
Foreign boards are refused conservatively. This is a retention heuristic with
a declared native scope, not a general future-turn simulation.

Actual same-scenario `OUTR/mm-future-retention-fixed`: both arms normal0/win6,
and the FULL trace JSONs are identical. Both pay T5 Sleight, retain physicalMM6,
naturally draw Opt T6, then pay MM and three Opt casts to opponent0. No nonconv/
fd-diverge markers. Full logSHA2b3b85b5e831c6a594b8eab8208329377a5bf307c1371bc6916222b0ffde3303;
firm dc15463ebbb3281377c6200dba9f946cf370abf140694c8c58977462b77b027e.
Receipt pins binary/cards/defaults/deck/scenarios/traces. The prior native
source3ef firm arm's unwonby6 is repaired in this constructed case.

Paid direct fixture: oldsource3ef1case/788assert/4expectedfailures only fully
spent pruned MM retention, both controllers; repairedsource6621case/800PASS.
It uses real Sleight payment, owned live resolution/replay, actual next-turn
end/untap/upkeep/draw/main boundary, and the negative last-U Opt cast-trigger
kill. Native hybrid/filter/Boilerworks/skip-untap/currentU/floating/metadata/
animation guards288assertPASS. Source662/testa8d final focused83/107756 baseline
PASS; default83/82pass only originalRing4assertions; human21/4625 and unpruned
21/6169PASS. Receipt `OUTR/verification-mm-native-guards-v2.json`.
An older fully-spent-MM put-back expectation was updated to assert current
bill failure AND future MM+Brainstorm retention; the first obsolete-expectation
failure is preserved. No ground-truth acceptance or Ring floor override.

Archival patch `cantrips-future-manamorphose-qualified-20261222.patch` records
source/test changes after qualified Bolt source3ef/test8f through source662/
testa8d only. It excludes experimental CMake. Private integration remains
blocked on the old-source PGO finishing and staging immutable cost/discard
apparatus; source662 is not final PGO/profile/aggregate/adoption certification.
The forecast's conservative treatment of passive opponent basic lands is being
checked separately before integration; the current actual repaired scenario
starts with no opponent land and adds a passive Plains at the next boundary.

Native-boundary qualification19:42UTC: source662's conservative guard refused
inert opponent basic Plains (334assertguardfixture/2expectedfailures, one per
controller). Separate provider commit967af1350/sourcea162 allows the five basic
names on the opponent side while preserving their state and excluding them from
our payment/untap projection. Official fresh incremental full core and final
83/107802 baselinePASS/defaultONLYRing4, paid800/native334/human4625/unpruned6169
PASS. `OUTR/verification-mm-native-guards-v3.json` pins sourcea162/testf5d.

Native-extended constructed scenario adds an actual tapped opponent Plains at
T5. Both d8b0 arms normally win6, with identical entire traces; receipt
`OUTR/mm-future-retention-opponent-basic/receipt.json`. Full logSHA
38c1d972188357080f186158a7d98c7c4e3c817ba6a2e44e0eca3d644d8fc228,
firm bbc3fcb543c991e3b78c6a85644f15523e18e8659dc05c44537e0854a0b1ed8a.
Archival qualified-v2 patch preserves a162/f5d after3ef/8f, excluding CMake.
Four separate provider behavior patches and exact testfile are staged in
`OUTR/integrate-repairs-v3.STAGED.json`; all four dry-apply to a copy of private
5bc and match the qualified provider exactly. PRIVATE remains unchanged until
PGO and immutable cost/discard apparatus preconditions are satisfied.
