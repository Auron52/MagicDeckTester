# Dragonstorm APPLY-DROP round 5 (ds-apply5): MTG_VISIBLE_CLOSER_KEEP -- report (2026-11-29)

Full write-up: `docs/design/dragonstorm-apply-drop-2026-11-26.md`, section "Round 5". Branch `wip/ds-apply5`, rebased
onto origin/phase-1-2-deck-analyzer 8e4653481. The parent lands the shared branch and accepts GT; nothing here did.

## The lever (DEFAULT ON, `=0` byte-identical)
The payment of a breakpoint opener that ends the named line (Apex of Power) keeps the visible creature closer
(Karrthus, Tyrant of Jund; the dominating one of several) payable. It acts only when the plain payment provably strands
the closer. In that case it makes the first fixed alternative that has a witness: the closer-colour float set aside, the
creature-only lands held, or a lump cracked in a closer colour. The opener's ten is credited in red only for a red-only
provider. An exact pre-check runs first.
Exactness limit: it never strands the closer where the old payment kept it, but it cannot prove it keeps every UNSEEN
post-Apex line. It is a play change that earned adoption by measurement.

## Play (measured before the CPU cut, unchanged by it)
- Event repros: need-later Karrthus 126 -> 63. Win turns s30101776 T7 -> T6 and s30145787 T6 -> T5; none slower.
- Gate (72,000 DS games per arm, oracle): need-later Karrthus 169 -> 65, undeclared 175 -> 74, 33 jobs faster, 0 slower.
- Held-out A/B (130 shapes, 88,800 games, seed base 5410000): net 0 everywhere except Dragonstorm standard -1 (one
  game faster); 0 slower games. Verdict: adopt, DEFAULT ON.

## CPU cut (exact)
1. The "no alternative" exit comes before the exact judge.
2. Two cheaper exits come before the closer pricing: no candidate creature in hand, and no off-colour float /
   creature-only land / lump. They are split into `VisibleCloserKeepMayApply`.
3. The caller tests `g_line_opens_unseen && generic > 0` first.
```
user instructions, lever on vs off      before the cut       after (final)
Dragonstorm, 200 games gi 25-224        +0.340 G  +0.176%    +0.07 G  +0.03%  (+0.027..+0.038%, 3 runs per arm)
Dragonstorm, 200 games gi 0-199         +3.698 G  +0.202%    +0.21 G  +0.011%
64 other decks x 25 games               +7.589 G  +0.143%    +1.81 G  +0.034%
```
The other decks' lever-OFF arm also fell 0.035%, so the final ON arm costs what the pre-cut binary cost with the
lever OFF. The residual +0.034% is just above the +0.03% target. It is the lever's own work where its gate holds: 50k
payments with a candidate closer and an alternative source, 785 of which take an alternative with no play effect. Going
lower means narrowing the scope, which is a play change and needs its own A/B. Numbers and stage counters:
`cpu_cut.txt`.

## Identity (pre-cut vs final; 0 digest, 0 avg, 0 units diffs everywhere)
- 6,000 Dragonstorm A/B ON-arm games (240 jobs).
- The three CPU sets, both arms (2,000 games per arm).
- 30 / 30 event repro game logs (`repro_identity.txt`).
- Units 4353 / 4353.

## Follow-ups (not done here)
- `LumpAwareBillPayableOpener`, the shared judge of the round-3/4 levers, credits Apex's ten in every bill pip colour.
  That is optimistic for Dragonstorm, which only names a red Apex. Narrowing it moves round-3/4 play and needs its own
  gate and A/B.
- Origin regression, lever OFF: Dragonstorm gi 11 seed 5410011 at play settings takes ~155 CPU-s on the rebased tree.
  The whole 25-game block took 10.7 s before the rebase. The time goes to EnumeratePlansCore ->
  SubsetPayableSequential (31%) and memcmp (24%), with UnlockOrderSearchByOrder at 7%. The likely source is
  945228291 (payable ritual / sacrifice cast ordering) and its follow-ups. Repro:
  `mtg decks/Dragonstorm/Dragonstorm.cod --profile decks/Dragonstorm/Dragonstorm.profile.json --seed 5410011 --game-index 11 --games 1`
- Residual need-later Karrthus shapes (gate does not apply): lines that end with a creature (s30142742, s30097325);
  Karrthus + Kolaghan with the named line past Apex (s30142087); the two-Apex hold (s30101776).
