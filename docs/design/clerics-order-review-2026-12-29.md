# Clerics: complete current-list cast-order proposal

**Status:** unreviewed full-order draft; unimplemented and unvalidated.
The current list has fifteen distinct nonland names. The shipped
`MTG_CLERICS_WATCHER_ORDER` provisionally puts the three creature-entry
life-gain watchers ahead of other creatures. That fix restored the
user-played seed 50014 T5 line and passed its held-out order-only A/B,
but `docs/design/analysis-Clerics.md` explicitly leaves the complete
cast order to the USER. Keep that watcher fix ON while evaluating this
complete default-OFF proposal.

| Position | Action | Reason |
|---:|---|---|
| Land | Play a land | Default before casts when it funds them. Search may hold the drop if a Well-triggered draw can supply a better land. The Karoo bounce and Westvale Abbey decisions remain searched. |
| 1 | Cast Soul Warden | One-mana entry life-gain watcher before other creatures. |
| 2 | Cast Soul's Attendant | Functionally similar watcher; a distinct cheap-first tie-break. |
| 3 | Cast Auriok Champion | Two-mana watcher; before Speaker and other bodies even though they may cost less. This preserves the seed 50014 dependency. |
| 4 | Cast Well of Lost Dreams | Once a watcher is present, later creature entries can create life-gain events and Well can turn them into searched card draws. It must precede Glowrider's noncreature tax when both can be paid. |
| 5 | Cast Heliod, Sun-Crowned | Converts later life gains into counters; his entry can itself trigger existing life-gain watchers and Well. The devotion gate and lifelink grant remain state-dependent decisions. |
| 6 | Cast Voice of the Blessed | Gains counters from the life-gain events triggered by its own entry when a watcher is already out; earlier Heliod can put another counter on it. |
| 7 | Cast Speaker of the Heavens | One-mana body and later Angel source; after the watchers and counter payoffs so its entry creates the most value. Its sorcery-speed tap activation remains a separate searched action. |
| 8 | Cast Mother of Runes | One-mana body. Its protection activation remains goldfish inert under the existing model. |
| 9 | Cast Leonin Relic-Warder | Two-mana body. Its optional linked exile remains searched; the passive opponent has no artifact/enchantment target. |
| 10 | Cast Fiend Hunter | Three-mana body; optional linked exile stays searched. |
| 11 | Cast Glowrider | Three-mana body, after Well because each copy raises the cost of casting Well. It does not tax Heliod's creature-card cast or Well's life-gain-trigger payment. |
| 12 | Cast Soltari Visionary | Three-mana attacker; its opponent-enchantment trigger is inert here. |
| 13 | Cast Master Apothecary | Three-mana body; its optional damage-prevention activation is inert against the passive opponent. |
| 14 | Cast Battletide Alchemist | Five-mana body; its optional prevention is inert here. |
| 15 | Cast Ancestor's Prophet | Five-mana life-gain payoff. Casting other Clerics first can supply its five untapped-Cleric activation cost in the same turn, including summoning-sick Clerics. The activation's chosen five remain searched. |

Positions 8–14 are distinct cheap-first tie-breaks within otherwise
independent bodies, except Glowrider's placement after Well. The main
dependency is the watcher and payoff chain in positions 1–7. A line
that cannot pay all of it must retain the existing payable subset
fallback; a rank cannot make an unpayable prefix mandatory. The search
still chooses Well's draw payment, Heliod's counter target, Speaker's
activation timing, Prophet's five Clerics, linked-exile targets, and
Westvale Abbey actions.

Before USER review, implement the complete table behind a default-OFF
Clerics flag. Pin the seed 50014 watcher-before-Speaker recovery and the
Well-before-Glowrider, Heliod/Voice/Speaker and Prophet action cases.
Measure paired standard and 2HG with only the full-order flag varied,
replay every slower game at depth 8/unlimited budget, and run the
oracle, scenario and viewer checks. Keep the full order off if it loses
at the shipped setting; keep the existing watcher fix on in both arms.


## Current-list name audit (2026-12-29)

The current main-deck land names covered by the land-drop row are **Plains**, **Orzhov Basilica**, **Cavern of Souls**, **Westvale Abbey**. The land drop and each land activation remain separate actions under the existing deck rules.
