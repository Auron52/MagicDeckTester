# Canyon reactive dig: the authored Staff certificate frontier

## Finding

The authored life535 `canyon_free_alternative` case was described as an
unresolved Staff internal payment. Its recorded board actually has three
Sunbaked Canyons and a Mountain,3life, Staff of Domination in hand, and a
Mountain-only library under ModernRWBurn. There is no Mystic in this scenario.
The cast costs3; the extra reported payment costs1.

GDB815 on the validated i105 binary traces that extra call to
ApplyPlanDirectBody. Disassembly identifies its call inside DigContDemandScope;
the matching source is TurnSolver.cpp's payment of sacrifice_draw_cost in the
reactive land-dig tail (currently line89879). This is Sunbaked Canyon's
`{1}, {T}, Sacrifice this land: Draw a card`, not Staff's self-untap.
The debugger and inferior finish normally; no source instrumentation is added.

Current i106 counterfactuals817 corroborate the attribution:

| Declared cast / lands | Gate certificate |
|---|---|
| Staff / three Canyons plus Mountain | ScriptShort: extra1 |
| Grafted Wargear / same lands | ScriptShort: extra1 |
| Staff / three Cities of Brass plus Mountain | pass |

Both artifacts cost3 and add no mana. Wargear has no1-mana activated ability
and there is no creature to equip. Cities preserve the one-mana paid-life
supply in this unmodified board but have no sacrifice-draw ability. Actual
cast validation accepts all three cases and leaves ownlife1/opponent20.
Card definitions were read before constructing the corrected controls.

Attempt816's third control mistakenly used absent Mana Confluence. It fails
before a meaningful control; driver exit1, engine exit not retained. The two
successful outputs and fixture error are preserved; no result is attributed
to that absent-card control. Corrected817 uses supported City of Brass and
retains every actual engine exit0.

## Evaluation and disposition

After spending three one-mana sources on the cast, the remaining Canyon is
required to tap for its sacrifice cost. No other source or float remains to
pay1. The ordinary tail's attempted draw cannot be paid. A strict short-script
report conservatively records that attempt; it does not prove that a required
Staff ability was omitted or that a useful legal line is missing.

This exact authored state has no opponent-damage, mill or alternate-win route:
its only nonland is Staff, and its library is Mountains. No added payment
model can produce a useful earlier win on these inputs. Do not add compound
Staff machinery solely to remove this report. Keep raw observations; this is
neither an oracle allowance nor a general closure of internal payments.

A genuine paid Canyon dig can reveal a new decision and still needs its own
complete continuation contract. Compound Staff loops and other guarded bills
remain separate coverage questions. A correction to the checker/segment boundary
must distinguish failed optional attempts from required payments, preserve actual
source mutations, and avoid presenting a prefix certificate as a whole plan.
No such code change or strategic prune is made in this review.

Raw GDB815, failed816 and corrected817 evidence is in the mana scratch s8.
