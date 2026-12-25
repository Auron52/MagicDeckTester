# Ancient Tomb pays when painless sources would do (deferred, 2026-12-25)

**Status: DEFERRED.** Not urgent for goldfishing; needed before 1v1, where life is a real resource. USER
2026-12-25: *"this is not something urgent for goldfishing, but will be relevant when we get to 1v1. So at some
point we'll need to clean it up."*

## The defect
On an unarmed board (every deck except Prevent Damage, which tracks damage events and pays life-aware), the
greedy payer taps Ancient Tomb (`{T}: Add {C}{C}. This land deals 2 damage to you.`) for generic pips while
painless sources that end the turn untapped could have paid. The 2 damage is charged (fixed 2026-10-27, see
`mana-completeness-oracle.md` section 7.1), so the life is really lost.

Measured on the shared head `3237607fc`: 10,000 Fungus games (seed 7720001, play settings). The Tomb was tapped
on 18,062 turns; on 741 of them (679 games) two or more Forests were still untapped at the end of the turn
(Forests only, so an undercount). Examples: game 1065 T4, Saproling Migration {1}{G} paid with the Tomb, two
Forests untapped all turn, life 16 -> 14; game 1035 T4, Beastmaster Ascension {2}{G} paid with Forest + Tomb, two
Forests untapped, 16 -> 14. Win turns do not move in goldfish (nothing punishes the life), which is why no tier
sees it. CMC Burn also runs the Tomb and was not checked.

## Root cause
The pay-pain-last band (`MTG_PAY_PAIN_LAST`, the plain-land key in `src/ai/ManaPayment.cpp`, search
"PAIN LAST + NARROW RESTRICTED FIRST") demotes a source only when its tap for THIS pip is a damaging COLOURED
mode, because a painland's `{C}` is its separate painless ability. Its comment says so explicitly: "nor is
Ancient Tomb's colourless burst (not a coloured mode)". With `tap_self_damage_any_mode` (the Tomb) every mode
hurts, so the exclusion is wrong for it; `kind == 1` computes `pain = (needed != Colorless)` and the Tomb's
generic pips get pain 0.

## Why a blind demotion is not the fix
Spending the Tomb's colourless on generic pips first keeps Forests free for later green pips this turn. Demoting
it everywhere can strand a later coloured cast. The sound shape: prefer the painless source only when the REST
OF THE KNOWN LINE stays payable without it (the line payer, `src/ai/LinePayProbe.cpp`, already answers "is the
rest of the line payable"). Life becomes a tie-break after line feasibility, never a reason to drop a cast.
Under the NC guard only the pre-hidden-event part of the line may be consulted (USER: *"We need to make the
tricky payment decision before we reveal the new cards."*).

## To do when picked up
1. Treat a `tap_self_damage_any_mode` source as painful for every pip in the pain band, gated on the line payer
   confirming the remaining line is payable with the painless alternative.
2. Check the other painful-colourless shapes for the same exclusion (any `tap_self_damage` source whose `{C}` is
   not a separate painless ability; the armed-board `dmgev::PainForTap` predicate is the reference).
3. Unit tests: the two Fungus boards above as fixtures (Tomb untapped, life unchanged), plus a board where the
   Tomb MUST pay generic because a later green pip needs the Forest.
4. Validate as a play change: held-out A/B on Fungus, CMC Burn and Prevent Damage (every deck net <= 0, slower
   games recover at `--depth 8 --budget-ms 0`), then smoke+regression GT.
