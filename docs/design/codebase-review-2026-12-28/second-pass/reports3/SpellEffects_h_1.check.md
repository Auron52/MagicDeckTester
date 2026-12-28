# Check of SpellEffects_h_1x.md and SpellEffects_h_1y.md

Read-only: code read and text searches, nothing built or run. `:N` = `src/core/SpellEffects.h:N`, TS = `src/ai/TurnSolver.cpp`,
SE.cpp = `src/core/SpellEffects.cpp`. No finding was refuted outright; 10 of 24 need a correction. The other 14 stand.
Three corrections change what to do: **1y-5's main recommendation goes against a ruling you already made**, **1x-3 drops to low**, and
**1y-1's proposed helper would not close the hole as written**.

## Corrections

### 1x-3. Tokens one call at a time: value is low, and the two sites called most important gain nothing
- `CreateToken` builds the card once per call and counts doublers once per call. `CreateTokens` only saves work when n > 1.
- The report says :49977 and :50102 "matter most". Their counts in `cards.json` are 1 for every card that uses them
  (`fade_creates_tokens`: Saproling Burst 1. `pay_token_count`: Slimefoot, King Darien, Usher of the Fallen, all 1). No gain there.
- Mavren Fein (:38472) and Sprout Swarm (:5815) are 1 too. The sites with n > 1 in a held deck: Krenko (:19989, grows with the board),
  Hunted Phantasm 5 (:17694), Hornet Queen 4 and Siege-Gang 3 (:17592), Saproling Migration and Lingering Souls 2 (:5815),
  Utvara Hellkite (:31501, one per attacking Dragon), Terastodon (:17581).
- The change is safe and the forward declaration already exists (:1299). Do it as tidying, with Krenko as the only plausible speed gain.
  Confirm with Goblins, not just Fungus and Buyback.

### 1x-5. Settled switches: right, with two fixes
- More tests name `TERA_DRAIN_DOOMED` than listed: also `test/unit/test_triad_permissions.cpp:3877, 4064`.
- `MTG_LEGACY_WHIFF_NO_SHUFFLE` is not in any `out/merged-*.md`; it is only in `out/SpellEffects_h_1.md`. Add it to the deletion
  list, or it will be missed.
- `fungus-cast-order-proposal-2026-11-13.md:428` (Q15) asks about *extending* the fade pre-float. That does not keep the switch alive.

### 1x-8. "Modified": the proposed fix is still incomplete
- Real as described. But "modified" means **any** counter, not only +1/+1, plus Equipment attached by **any** player (CR 700.9). The code
  tests only +1/+1 counters, and `CountEquipmentAttachedTo` filters on the controller.
- Fix all of it at once: any counter with count > 0 (and the named counter fields, if they can sit on a creature), or any attached Equipment.
  Correct the rule number in the comment (it cites 701.48). Still no deck affected.

### 1y-1. `LegendCopiesInterchangeable`: real, but the helper it would borrow has its own gaps
- Confirmed by comparing all 83 data members: the listed fields are not read. `storage_hold_this_turn`, `fresh_hold_exempt`,
  `upkeep_sac_tutor_source` and `ring_bearer_controller` are also missing.
- The report says to move TS:85079-85145 and add two fields. `HumanTwinPermanents` misses **six** that carry play: `temp_indestructible`,
  `temp_base_set`, **`unearthed`**, **`sac_at_end_step`**, **`destroy_at_end_if_attacked`**, **`return_at_end_step`**.
  `created_by_number` is left out on purpose (its comment says why). Moving it as proposed would leave `unearthed` uncompared here.
- That makes `HumanTwinPermanents` a small latent bug by itself: its comment claims every field that can affect play is compared.
- The Ring claim holds: Fiery Inscription is the only card that tempts, and only Cantrips holds it.
- Keep the Shrine age rule and the "attached to it" test outside the shared helper, as the report says.

### 1y-3. Shroud by hand: one defective copy, not three
- `ResolveLandfallTargetCounters` (:14235) does miss the printed keyword and Sterling Grove. Confirmed.
- TS:31016-31035 and TS:31508-31524 are **not** missing anything they need. They look for the *Greaves to move away*, a card number.
  `CreatureHasShroud` returns 0 for the printed keyword and for Sterling Grove (:7793, :7808), so those hosts have no such number.
  Listing them there would be wrong. For attaches the full test runs earlier, when targets are collected (for example TS:47389, 47404).
- So: share the gathering code if wanted, but only :14253 needs the two extra tests.
- Greaves: 13 lists by my count (current and archived), not 12.

### 1y-4. Draws missing from the log: right, with two notes
- All seven sites confirmed. `GameEngine.cpp:2479` does log a hand difference for "draw spells", but Unite the Coalition has none of the
  fields it tests, so `EffectHandler.cpp:944` really is unlogged.
- TS:93714 is the search's copy. The search logs through `g_apply_logger`; `TrickDraw` writes to `g_reveal_logger`. Using `TrickDraw` there
  would not fill the apply log. It does no harm, but the executor/applier log comparison would then differ.
- The loops that stop at an empty library (Celes :18124, Braingeyser :20096, :20959, Unite) have the same rules gap as Guild Summit: an
  attempted draw from an empty library should lose. Treat that as one decision, not as something to keep silently.

### 1y-5. Target choices with fixed limits: the first recommendation should be dropped
- The limits are in the code as listed. But the report says the landfall row "matters most", because the Landfall deck holds Phylath.
  In that deck the search does not fan this choice at all: TS:120842 skips it when `LandfallCounterTargetIsPick` is true, and
  `LandfallProvider` returns true (`DecisionProviders.cpp:9225`).
- That is your ruling of 2026-10-20 ("this should have been just the pick", quoted at `HeuristicArm.h:525`; default on). It was made partly
  because this fan had games running past two hours. One rank per trigger would reopen it.
- Landfall is the only list holding Phylath, and no list holds Scythecat Cub, so the first two rows affect no current deck.
- The limit of 4 is also disclosed, in the comment at TS:120832.
- What remains is the dig and proliferate limits (Beasts). Count how often they are reached before changing anything. Value: **low**.

### 1y-7. Incinerator death loop: the risk is real in the code, but cannot fire from our side today
- Confirmed: after a kill at the last slot whose death trigger removes another permanent, `battlefield[i]` is one past the end.
- Midrange Burn's creatures are Monastery Swiftspear, Grim Lavamancer and Chandra's Incinerator. None has a death trigger, so value is **low**.
- `SbaKillDeadCreatures` skips animated noncreature cards (`CounterPingSbaDead` tests `card.IsCreature()`), so it is not a drop-in swap.
  The minimal safe fix is a bounds check after each kill (`i = std::min(i, battlefield.size())`).

### 1y-8. Finished diagnostics: right, but one is a judgement call
- `MTG_HASTE_TAP_STATS`: delete. Its counters sit only on the "rescued by haste" path, so expect no measurable speed gain.
- `MTG_TOKEN_STATS`: its comment (:11444-11460) says it is the only throughput probe for the worst Fungus keep cells, because those
  cannot be run to the end. Ask before deleting. Off, it costs one plain load per site.
- Soulbond counters: confirmed, and they only run in decks with soulbond.

### 1y-9. Xenagos and Athreos: right, but the -1 case is only possible through a provider
- The scripted pins are used only when >= 0, and both provider functions start at rank 0. The clamp is a guard, not a fix.

## Confirmed as written

| Finding | What I checked |
|---|---|
| 1x-1 | :3102 has no gate; both permission cards are in one deck each. It is worse than stated for a top card with an Adventure, Bestow or Morph: each check also builds a name and does a string lookup (:3109-3118). Two more callers: TS:90522 and TS:94653. `MayCastTopMerfolk` (:2946) needs the same stamp |
| 1x-2 | All four callers read; there are no others. Same family, not listed: fading, oil and -1/-1 counters are applied later, in `FireEtbWatchers` (:15118-15165), so a doubler entering in the same event wrongly doubles them. No deck does this |
| 1x-4 | Both overloads read; the prefilter gives the same answer. Only helps for creatures that entered this turn; older ones leave before the walks |
| 1x-6 | Counter read only at `ManaOracle.cpp:5372, 5403`; three callers build the list first. The off-oracle case can also return early on `size <= count`, so the string compare is rare |
| 1x-7 | `opponent2_graveyard` is not emptied; owners are set only at `TriadPermissions.h:74` |
| 1x-9 | :7148 and :7095 read. Item 1: the card is pushed even for a token, before the `is_token` test |
| 1x-10 | The three parsers and the name fold were read. 299 = 1 + 12 + 66 + 220 is right |
| 1x-11 | All mixer copies are identical; `CoinFlipMix` (:39679) already is the wanted helper, so move that one beside `SaltSeed`. The coin flip uses its own salt (`coin_flip_salt`), so leave it out of the second helper |
| 1x-12 | Rows read, all correct |
| 1y-2 | Both walks and all named callers read; 17 lines of `TurnSolver.cpp` name the function. The size assert is in `src/ai/Dominance.h`, not `src/core` |
| 1y-6 | Both comments and both tracker entries read. They contradict each other |
| 1y-10 | A limit of 255 gives 8 copies. Only the probe path always pays this; the normal path uses a small limit |
| 1y-11 | Spot-checked 9 rows, all correct. `CanAutoFireAltPayload` is called only at TS:96350 (`AIEngine.cpp:8052` is a comment) |
| 1y-12 | Items 1-7, 9 and 10 read. Item 1: the only card is Umezawa's Jitte, value 2. Item 3: Thrumming Hivepool and Kinsbaile Cavalier need neither field. Item 6: no unknown token keyword in `cards.json` |

## Order I would use
1x-1 and 1y-2 together (one round of new deck stamps), then 1x-4. Next 1y-1 with the six extra fields, 1x-2, and the one-line
fix in 1y-3. Then the deletions in 1x-5 and the haste statistics. 1x-3 and 1y-7 are low.

## Not checked
Speed shares (nothing was run); the deck documents behind the 1x-5 switches; most rows of 1y-11; 1y-12 item 8; whether an opponent's creature in Midrange
Burn games could have a death trigger that removes another permanent.
