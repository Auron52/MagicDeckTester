# Resource-model cache dependencies

The board-part cache in `src/ai/manasolve/ResourceSolver.cpp` is a correctness
boundary. A reused `GameState` address does not imply an unchanged mana model.
Its fingerprint must distinguish every live input that can change source
availability, faces, yield or restrictions. A successful final engine replay
does not make an independently stale gate or bound correct.

## Observed failures

The live `MTG_RESOURCE_BOARD_CHECK=1` control exposed missing inputs that the
previous full unit suite did not exercise. Three focused regressions fail on
the preceding implementation:

| transition on the same board | required model change |
|---|---|
| Replace a nonland graveyard card with a name-only land, or consume the last land | Deathrite Shaman gains or loses its tap offer |
| Attach or move Lightning Greaves while its mana creature is new | The creature gains or loses permission to tap |
| Add or spend Tendo Ice Bridge's dedicated charge counter | Its coloured faces appear or disappear; its colourless face remains |

The first control had 505 mismatches. The previous frozen i79 binary reproduces
501 in the isolated Five Colour job. Adding graveyard fuel alone fixes its
focused regression but leaves those equipment-related live mismatches. The
subsequent equipment correction clears that isolated job; the full control
then retains four Tendo mismatches in Gods. Preserve that sequence when
reporting the repair, rather than calling the first partial fix complete.

The prototype now keys canonical graveyard land fuel when an owned source
needs it, the Equipment host and derived haste permission, and the dedicated
charge/storage counter fields. Those counters are separate from `CounterList`.
This is cache identity work, with no new strategic choices or mana prune.
Final build588 and verify589 pass: all 4,846 unit cases and the full
188-game control have zero board or enabler mismatches. Outcomes remain
exact; one A control uses 102 fewer work units. Report §92 and
`logs/mana-proto-a/cache-cycling589/validated590.json` retain the scope.

## Remaining audit

One concrete code-audit lead remains: a power-scaled dork uses
`ScaledDorkCount` -> `CombatPowerOf`. The fingerprint does not explicitly
include temporary power bonuses. Test Marwyn on the same board before and
after a temporary pump, with a cost that requires the increased yield. Clear
the line memo while retaining the board cache, check both directions, and
replay every positive certificate. This is an unverified cache-dependency
lead, not a demonstrated missed full-game win or a supported exclusion.
If confirmed, prefer keying the canonical live power/yield for that source
class, as the existing scaled-land fingerprint keys its canonical profile.
Measure its cost in the hot fingerprint path.

Also check the inputs to conditional tap-life permission, granted/replaced
abilities, and source-specific pool or hand gates against the canonical
functions. Current printed tap-life-payment sources cost one life; do not
invent an alive-state counterexample merely by querying a dead player.
Lifetime or compound-resource gaps remain distinct from cache identity.

In particular, a correct Deathrite availability key does not itself model a
shared stock of graveyard lands across multiple taps or the birth of new
fuel within a line. Those are finite-resource constraints and need separate
engine witnesses and model support. Life-prefix repair already has an
explicit similar boundary for certificate-less gates and continuations.

## Verification and cost

Keep `MTG_RESOURCE_BOARD_CHECK` enabled in meaningful mixed live controls as
well as focused fixtures. A clean small fixture is insufficient: the
505-mismatch control passed all ordinary outcome/digest checks and the old
full unit suite. Keep raw mismatches, uncapped witnesses and explicit scope.
A future whole census with cache verification should cover the remaining
source classes, including the separately heavy decks.

This path is hot: the measured Gods1060480 game performs roughly 2.9 million
prefilter/model rebuilds. Reuse canonical inputs, avoid unrelated state in
keys, and measure overhead. Do not retain an unsound cache to meet a CPU
number, and do not claim an entire source family correct from one repaired
fingerprint dependency.
