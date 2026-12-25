# Confusion: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned (USER 2026-08-21 bucket doctrine;
USER 2026-11-26: *"the bucketing approach is what we should be using. In other words dividing cards into buckets by
function"*). Card facts: `cards.json` on `wip/ctl-premerge` (Karn, Lattice, Sprawl, Wild Growth, Enlightened Tutor, Ranger of
Eos, Cultivate, the lands) and the research drafts in `logs/control-decks/Confusion/` (README-C, README-D). The plan comes
from the cast-order draft (`docs/design/cast-order-drafts-2026-12-25/Confusion.md`).

List (60): 4 Confusion in the Ranks, 3 Glitterfang, 4 Norin the Wary, 3 Genesis Chamber, 1 Mycosynth Lattice, 4 Utopia
Sprawl, 2 Wild Growth, 4 Enlightened Tutor, 4 Fleeting Effigy, 4 Reinforced Ronin, 2 Cultivate, 1 Ranger of Eos, 2 Karn, the
Great Creator, 22 lands. Sideboard: Karn's wish toolbox (README-D CF-SB-1 default). A wished card enters the hand and is
bucketed by the role named below.

## 1. The deck's plan, and why it discards

* **Duel (the real mode):** ramp into Confusion in the Ranks, then turn every creature we cast into a steal. Glitterfang
  returns to our hand at every end step. Norin returns after any cast. Genesis Chamber doubles the entrants with Myrs. Karn
  plus Lattice is a second axis: a lock, and a symmetry risk.
* **The cleanup is FREQUENT here, and that is specific to this deck.**
  * Glitterfang returns to its owner's hand at the beginning of EVERY end step.
  * Fleeting Effigy and Reinforced Ronin return at their controller's end step.
  * All of this happens BEFORE the cleanup, so a turn that recast three recurring creatures ends with them back in hand.
  * Low curve plus ramp: the hand drains of spells slowly while the returners keep coming back.
* **What to shed:** a returner is a free recast every turn, so it is NOT the first shed. Surplus lands and ramp go first
  once the mana is there. Then the dead duplicates:
  * a second Confusion: its triggers on the same entrant are voided after the first swap (README-C §2);
  * a second Karn or Norin: both are legendary.
* **Goldfish:** README-C CF-C1 recommends duel-only. If goldfish is kept, Confusion is dead there except on the Lattice and
  artifact-land lines (section 4).

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Cleanup (hand over 7), executor and rollout | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. The main site. |
| Owner-picks forced discard by an opponent | the discarding side's own cleanup ranking | Same order, once duel hidden information (W3) is wired. |
| Reinforced Ronin's channel | a self-discard COST | Not reached: the card discards itself. Whether to channel is searched. |
| Relic of Progenitus, The Stone Brain (wished) | exile, not discard | Not reached. |

Provider: none names this deck. On `GenericProvider`'s max-MV shed it would shed Lattice (6) and Confusion (5) first, the
engine before the surplus lands. The rule belongs in the `ConfusionProvider` the cast-order draft proposes, behind
`MTG_CONFUSION_BUCKET_DISCARD`, **default OFF until the USER approves**.

## 3. Buckets, DUEL (the deck's real mode)

Every quota counts the **battlefield as well as the hand**. **Mana sources** = lands, plus Utopia Sprawl and Wild Growth on
the battlefield (each adds one mana). Keep priority, highest first. Only the overflow of each quota is shed. A card fills
the highest bucket with room.

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K1 | MANA-1 | lands | up to 4 mana sources |
| K2 | ENGINE | Confusion in the Ranks | 1, while we control no Confusion |
| K3 | STEAL FODDER | Glitterfang, then Norin the Wary | Glitterfang up to 2 in hand; Norin 1 in hand, and none while a Norin is on OUR battlefield (legend rule) |
| K4 | MANA-2 | lands | up to 5 mana sources; 6 while Lattice or a second 4+ drop is kept |
| K5 | CHAMBER | Genesis Chamber | 1 in hand, while we control fewer than 2 (two untapped Chambers make two Myrs per creature, so a second one is live) |
| K6 | KARN | Karn, the Great Creator | 1, while we control no Karn |
| K7 | TUTOR | Enlightened Tutor (while Confusion or Chamber is missing), then Ranger of Eos | 1 each |
| K8 | RAMP | Utopia Sprawl, Wild Growth, Cultivate (this order) | only while we have fewer than 5 mana sources |
| K9 | PRESSURE | Fleeting Effigy, then Reinforced Ronin (its channel keeps it from being dead) | no cap |
| K10 | LOCK | Mycosynth Lattice | 1, only while a Karn is ours or kept in K6. Otherwise it goes to K12: without Karn it mainly turns the opponent's land drops into swaps against us |
| K11 | FODDER OVERFLOW | Glitterfang beyond 2, then Norin beyond K3 | no cap |
| K12 | SURPLUS / DEAD | Lattice without Karn; a second Confusion (only its own entering swap is live); a second Karn while one is ours (legend rule); Chamber beyond 2; ramp beyond K8; Enlightened Tutor once Confusion and a Chamber are ours; lands beyond K4 | shed first |

**Shed order, most expendable first** (within a bucket the overflow goes first, in the stated order):
* K12, in this order: surplus lands (land order below), surplus ramp (Cultivate, Wild Growth, Utopia Sprawl), the
  Enlightened Tutor beyond need, a second Karn, Chamber beyond 2, a second Confusion, Lattice without Karn;
* then K11 -> K10 -> K9 (Ronin, then Effigy) -> K8 -> K7 (Ranger, then Enlightened Tutor) -> K6 -> K5 -> K4 -> K3 (Norin,
  then Glitterfang) -> K2 -> K1.

**Land order among surplus lands** (shed first, one per position):
1. a basic Plains;
2. a basic Mountain;
3. a basic Forest (kept longer while a Utopia Sprawl in hand lacks a Forest host);
4. Boros Garrison;
5. Jetmir's Garden;
6. a fetchland;
7. a shockland (Stomping Ground and Temple Garden are Forests for Sprawl);
8. a wished artifact land (Great Furnace, Ancient Den, Treasure Vault). Under Confusion, its land drop is an artifact
   entrant and steals.

## 4. Buckets, GOLDFISH (only if the deck stays goldfish-enabled)

Shed order, most expendable first, one bucket per position:
1. **DEAD:** Confusion in the Ranks while neither Lattice nor an artifact land of ours is in play or in hand (it has nothing
   to swap with), then a second Karn.
2. **SURPLUS LANDS:** beyond 5 mana sources (beyond 6 while Lattice is kept).
3. **SURPLUS RAMP:** Cultivate, Wild Growth, Utopia Sprawl, once we have 5 sources.
4. **NORIN BEYOND ONE.** Norin never deals damage (its own attack exiles it), but each re-entry makes a Myr with Chamber.
5. **LATTICE:** kept only with a Karn, for the +1 animate (a 6/6) or the land-steal ramp with Confusion.
6. **ENLIGHTENED TUTOR:** finds Chamber or Lattice.
7. **RANGER OF EOS:** fetches two 1-drops.
8. **KARN:** the +1 animates Chamber (2/2) or Lattice (6/6); the −2 wishes.
9. **LANDS within 5.**
10. **REINFORCED RONIN.**
11. **FLEETING EFFIGY** (hasty 2/2, firebreathing).
12. **GLITTERFANG** (hasty 1/1, returns every end step).
13. **GENESIS CHAMBER:** each recast and Norin return becomes a lasting Myr. Kept last.

## 5. Deck-specific exceptions

* **Never shed the last Forest-type land while a Utopia Sprawl is in hand** and we control no Forest (Sprawl needs a Forest
  host).
* **A returner just bounced is not "spare".** At the cleanup, a Glitterfang, Effigy or Ronin that came back this end step
  counts in its bucket like any other copy. The quotas count copies, not where the copy came from.
* **Norin on the opponent's side or in exile does not count** toward the "a Norin is on OUR battlefield" test: a second
  Norin is castable then.

## 6. Open USER questions (each with the default the draft takes)

1. **Duel-only (README-C CF-C1)?** It decides whether section 4 is ever used. **Default: duel-only; section 4 kept as a
   contingency.**
2. **Steal fodder above the 5th mana source** (K3 above K4). Glitterfang and Norin are the engine's fuel, while the 5th
   source only matters until Confusion is cast. **Default: as listed.**
3. **Lattice only with Karn (K10), otherwise surplus.** Without Karn, Lattice's main effect in the duel is that every land
   the opponent plays becomes an entrant that can take our Karn or Confusion. **Default: as listed.**
4. **A second Genesis Chamber is live** (K5 quota 2). By the card text each untapped Chamber triggers separately.
   **Default: yes.**
5. **One index or a searched bucket?** **Default: one index** (the house precedent).
