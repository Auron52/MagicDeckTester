# Esper Curse Control: discard buckets (AGENT DRAFT for USER review, 2026-12-25)

**Status: proposal only. Nothing is built or adopted.** Discard buckets are USER-owned (USER 2026-08-21 bucket doctrine;
USER 2026-11-26: *"the bucketing approach is what we should be using. In other words dividing cards into buckets by
function"*). Card facts: `cards.json` on `wip/ctl-premerge` (Misfortunes, Splendor, Nodes, Thoughtseize, Inquisition, Ponder,
Brainstorm, Swords, Memory Lapse, Reflecting Pool) and the research drafts in `logs/control-decks/Esper Curse Control/`
(README-E). The plan comes from the cast-order draft (`docs/design/cast-order-drafts-2026-12-25/Esper Curse Control.md`).

List (60, no creatures): 4 Inquisition of Kozilek, 4 Thoughtseize, 3 Supreme Verdict, 2 Porphyry Nodes, 4 Curse of
Misfortunes, 3 Ponder, 4 Brainstorm, 1 Cruel Reality, 1 Curse of Fool's Wisdom, 1 Overwhelming Splendor, 3 Swords to
Plowshares, 4 Memory Lapse, 1 Curse of Unbinding, 1 Curse of Surveillance, 1 Curse of Thirst, 23 lands (12 fetchlands).

## 1. The deck's plan, and why it discards

* **The win is the curses, mostly PUT for free by Curse of Misfortunes.** At each of our upkeeps it searches the LIBRARY for
  a Curse whose name is not yet on the opponent. So **a curse in hand is a curse Misfortunes cannot put.** It is still worth
  hard-casting (5-8 mana), but it is not worth more than an answer once Misfortunes is out.
* **Curse of Fool's Wisdom has madness {3}{B}.** Discarding it with {3}{B} open CASTS it for 2 less than its {4}{B}{B} hand
  cost. That makes it the first card to discard when its madness cost is payable (the Madness / Vampires precedent: a payable
  madness card first).
* **Where the order is read:**
  * The **Brainstorm put-back** (4 copies): `PutBackRanking` defaults to the deck's shed order, and orders the searched
    put-back fan. This is the most frequent reader here.
  * The **cleanup**: a draw-go deck in the duel.
  * **Thoughtseize targeting ourselves** (README-E Q2): our own searched pick, reached only for the madness line.
* **Goldfish:**
  * dead: Memory Lapse (`goldfish_inert`), Swords, Verdict and Nodes (no bodies), and Splendor's creature clause;
  * the discard spells hit the passive opponent's dealt hand (integration Q6).

## 2. Engine discard sites this applies to

| Site | Hook | What the buckets do there |
|---|---|---|
| Brainstorm: put two back on top | `PutBackRanking` (default = the shed order) | ORDERS the searched put-back candidates; never narrows them. |
| Cleanup (hand over 7), executor and rollout | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` | Decide the shed. |
| Thoughtseize / Inquisition targeting ourselves | the searched self-target pick (`OffersDiscardSelfTarget`, README-E Q2) | The pick is searched; the order is its default. Reached only for the madness line. |
| Owner-picks forced discard by an opponent | the discarding side's cleanup ranking | Same order, once W3 hidden information is wired. |
| Ponder's reorder | not a discard (keep the three in order or shuffle) | Not reached. |

Provider: none names this deck. On `GenericProvider`'s max-MV shed, the deck would shed Splendor (8), Cruel Reality and
Unbinding (7) first, its best hard-cast clocks. The rule belongs in the `EsperCurseProvider` the cast-order draft proposes,
behind `MTG_ECC_BUCKET_DISCARD`, **default OFF until the USER approves**.

## 3. Buckets, DUEL

Every quota counts the **battlefield as well as the hand**. Keep priority, highest first. Only the overflow of each quota is
shed. A card fills the highest bucket with room.

| # | Bucket | Members | Quota (hand + battlefield) |
|---:|---|---|---|
| K0 | MADNESS (discard sites only, never the put-back) | Curse of Fool's Wisdom, while {3}{B} is payable now | shed FIRST: the discard casts it |
| K1 | MANA-1 | lands (a fetchland ahead of a basic while a Brainstorm is held) | up to 4 lands |
| K2 | ANSWER CORE | answer order below | 2 in hand |
| K3 | ENGINE | Curse of Misfortunes | 1, while we control no Misfortunes |
| K4 | MANA-2 | lands | up to 5; 7 while a 7-drop is kept (Cruel Reality, Unbinding); 8 for Splendor |
| K5 | SWEEPER | Supreme Verdict | 1 (if not already kept in K2) |
| K6 | HARD-CAST CLOCK | curse order below | 2 in hand while no Misfortunes is ours (hard-casts are the only clock); 1 while one is |
| K7 | CANTRIPS | Brainstorm, then Ponder | 2 |
| K8 | ANSWER OVERFLOW | answers beyond K2 / K5, same order | no cap |
| K9 | CURSE OVERFLOW | curses beyond K6, same order | no cap |
| K10 | NODES | Porphyry Nodes | 1, while the opponent has creatures |
| K11 | SURPLUS | lands beyond K4; a second Misfortunes while one is ours (each puts one curse a turn, so a second still adds puts, but late); late discard spells (see exceptions); cantrips beyond 2 | shed first after K0 |

**Answer order** (K2, K8; best first, one card per position):
1. Memory Lapse: answers anything for 2, and protects our own curse turn.
2. Swords to Plowshares: one mana, any creature.
3. Supreme Verdict: an uncounterable reset.
4. Thoughtseize: the best early; the 2 life matters against Burn.
5. Inquisition of Kozilek: mana value 3 or less.

**Curse order** (K6, K9; best first, one card per position; README-E Q3's put order):
1. Cruel Reality.
2. Curse of Thirst.
3. Curse of Unbinding.
4. Curse of Fool's Wisdom (when its madness is NOT payable; see K0).
5. Overwhelming Splendor.
6. Curse of Surveillance.

**Shed order, most expendable first:**
* K0;
* K11: surplus lands (land order below), cantrips beyond 2, late discard spells, a second Misfortunes;
* K10;
* K9 (Surveillance, Splendor, Fool's Wisdom, Unbinding, Thirst, Cruel Reality);
* K8 (Inquisition, Thoughtseize, Verdict, Swords, Memory Lapse);
* K7 (Ponder, then Brainstorm);
* K6 -> K5 -> K4 -> K3 -> K2 -> K1.

**Land order among surplus lands** (shed first, one per position):
1. a basic Plains;
2. a basic Swamp;
3. a basic Island;
4. Reflecting Pool (it never makes a colour on its own);
5. Glacial Fortress;
6. a shockland;
7. a fetchland (it shuffles away a Brainstorm put-back).

## 4. Buckets, GOLDFISH

Shed order, most expendable first, one bucket per position:
1. **MADNESS:** Fool's Wisdom when {3}{B} is payable (discard sites only).
2. **DEAD:** Memory Lapse, Swords to Plowshares, Supreme Verdict, Porphyry Nodes (this order). None has a target against the
   passive opponent, unless it has bodies.
3. **SURPLUS LANDS:** beyond 5, beyond 7 while a 7-drop is held.
4. **DISCARD SPELLS:** Inquisition, then Thoughtseize. They hit the dealt hand: a fairness question (Q6), not a clock.
5. **OVERWHELMING SPLENDOR:** a curse for Misfortunes to count, but no clock in goldfish.
6. **CURSE OF SURVEILLANCE:** cards for us, no clock.
7. **PONDER.**
8. **BRAINSTORM.**
9. **CURSE OF FOOL'S WISDOM** (hand cast).
10. **CURSE OF UNBINDING:** steals attackers from their library.
11. **CURSE OF THIRST.**
12. **CRUEL REALITY:** 5 life a turn on an empty board.
13. **LANDS within 5.**
14. **CURSE OF MISFORTUNES:** the engine. Kept last.

## 5. Deck-specific exceptions

* **The madness bucket (K0) applies only to a real discard** (the cleanup, a self-Thoughtseize). At Brainstorm's put-back,
  Fool's Wisdom is ranked by the curse order, because putting it back casts nothing.
* **Discard spells late:** once the opponent's hand is 1 card or fewer (known in the duel), Inquisition and Thoughtseize
  drop to K11.
* **A curse already on the opponent:** a hand copy of a curse whose NAME is already attached is still castable, since
  "doesn't have the same name" binds only Misfortunes' put. But it adds only that copy's own trigger, so it drops to K9.
* **Fetchland vs basic within K1:** while a Brainstorm is held, keep a fetchland over a basic (the put-back shuffle).

## 6. Open USER questions (each with the default the draft takes)

1. **Fool's Wisdom first when its madness cost is payable (K0)**, at real discard sites only. **Default: yes** (the Madness
   precedent).
2. **Duel answer order** Memory Lapse > Swords > Verdict > Thoughtseize > Inquisition, **and core size 2**. **Default: as
   listed.**
3. **A curse in hand is worth less once Misfortunes is out** (K6 quota: 2 without Misfortunes, 1 with). The reason: Misfortunes puts from the
   library, so once it is out a curse in hand only adds a hard-cast. **Default: as listed.**
4. **The put-back reads the same order** (PutBackRanking default), apart from the K0 exception. **Default: yes, one list.**
   The alternative is a separate put-back list.
5. **Late discard spells drop to surplus** once the opponent's hand is 1 card or fewer. **Default: yes.**
6. **One index or a searched bucket?** **Default: one index.**
