# Research drafts: Indestructible Control (2026-12-28, agent tag `indestructible`)

Deck: `decks/Indestructible Control/Indestructible Control.cod` (60: 21 lands, 11 rocks, 28 spells, no creatures).
Branch `wip/ctl-indestructible` (based on `feature/control-mode` 964e04b20). Ledger:
`docs/design/analysis-Indestructible Control.md`; USER questions: `docs/design/control-decks-user-questions.md`,
section "Indestructible Control" (IC-0 .. IC-9). Oracle text from Scryfall (2026-12-28).

| Card | Tier | Mechanic | Draft |
|---|---|---|---|
| Tezzeret, Betrayer of Flesh | 3 | searched loot (+1), permanent base-4/4 artifact animation (-2), artifact-tap draw emblem (-6); static unmodelled (IC-8) | `tezzeret-betrayer-of-flesh.json` (sub-agent; commit 7db685fea on `wip/ctl-indestructible-tez`, cherry-picked) |
| Austere Command | 2 | 4 new P4 ModalModes (destroy-all), choose 2; P2 pre-float axis per plan | `austere-command.json` |
| Armageddon | 1 | P2 destroy_all_types [Land] | `armageddon.json` |
| Boros Signet | 1 | Izzet Signet clone | `boros-signet.json` |
| Talisman of Creativity | 1 | painland-model rock | `talisman-of-creativity.json` |
| Force Spike | 1 | counter_unless_pays 1 | `force-spike.json` |
| Spell Pierce | 1 | identical to `wip/ctl-delver`'s entry | `spell-pierce.json` |
| Darksteel Citadel | 1 | indestructible artifact land | `darksteel-citadel.json` |
| Razortide / Rustvale Bridge | 1 | indestructible tapped dual artifact lands | `razortide-bridge.json`, `rustvale-bridge.json` |

`draft-index-entries.json` holds this folder's entries in `logs/control-decks/draft-index.json`'s format, for the
integrator to append (that index lives untracked in the primary checkout).
