# Cantrips: complete action-order draft

**Status (2026-12-29):** Proposal for USER review, not implemented or
validated. The current main deck has twelve distinct nonland names and
five land names. `CantripsProvider` already has USER-directed keep,
discard, top-card, and priority-window policies; this draft preserves
them. Draw spells are order-opaque today, so an implementation must
apply the reviewed order to their actual cast sequence and reopen the
search after each draw.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play the chosen land | Island, Steam Vents, Sulfur Falls, Cascade Bluffs, and Izzet Boilerworks share the slot. Prefer a land first when it funds the line; keep the option to decline it. If a payable cantrip can reveal a better land in nonclairvoyant play, preserve a cantrip-first branch. Boilerworks' tapped entry and bounce remain searched. |
| 1 | Cast Guttersnipe | The USER's preferred goldfish payoff: each later instant or sorcery deals two to the opponent. Establish it before the cantrip chain when payable. |
| 2 | Cast Fiery Inscription | Another two-damage instant/sorcery watcher. Its entry Ring temptation is separate; prefer it before later spells. |
| 3 | Cast Talrand, Sky Summoner | Backup payoff: later instant/sorcery casts make flying Drake tokens that attack on later turns. |
| 4 | Cast Gitaxian Probe | Prioritize a zero-mana/life-paid draw when its life payment is acceptable. It triggers any watchers already out; the opponent-hand look is inert against the passive opponent. |
| 5 | Cast Manamorphose | Mana-neutral draw when its two-mana upfront payment is available; its colour choice can fund later casts. |
| 6 | Cast Portent | Arrange or shuffle our top three before a later draw cantrip. Its own draw waits until the next upkeep. Goldfish play keeps the USER-approved own-library-only target restriction; human play and the unpruned audit can target the opponent. |
| 7 | Cast Brainstorm | Draw three and put two back. Prefer before Ponder or Preordain when a following look can move unwanted put-backs away. Keep the full put-back search. |
| 8 | Cast Ponder | Look at three, rearrange or shuffle, then draw; it can clear Brainstorm's unwanted put-backs. Keep the full top-card choice. |
| 9 | Cast Preordain | Scry two then draw, also clearing unwanted top cards after Brainstorm when useful. |
| 10 | Cast Sleight of Hand | Choose one of the top two into hand and put the other below; retain its searched choice. |
| 11 | Cast Opt | Instant-speed scry and draw. Main-phase plans still search its cast; the USER-approved goldfish response/preparation-priority prune remains in force. |
| 12 | Cast Lightning Bolt | Face damage after chain-building, or earlier when it creates immediate lethal. It is also an instant/sorcery watcher trigger. |

**Draw and phase windows.** Every cantrip draw can produce another
payoff, land, cantrip, or Bolt and must open a new searched continuation.
Manamorphose's colour choice and the top/put-back/scry choices remain
searched. Portent's delayed draw occurs at the next upkeep. The existing
USER-approved goldfish priority prune stays in place; any 1v1 response
window is outside this main-phase order. This table orders selected
casts; it does not force every payable cantrip to be spent before a
payoff or a certain win.

**Review points.** Check Guttersnipe versus Fiery Inscription, the
Brainstorm→Ponder→Preordain sequence, and Portent's place before the
immediate draws. The USER's earlier keep/discard preference for strong
and free cantrips informs this proposal but does not settle their cast
order. After review, implement a deck-only default-OFF arm and measure
paired standard and 2HG play with exact slower-game replays, including
draw-after-payoff and Brainstorm/shuffle lines.
