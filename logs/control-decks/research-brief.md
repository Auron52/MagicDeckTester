# Control-deck card research brief (Stage 2 per-card research, analyze-deck skill)

You are ONE per-card research agent in the Stage-2 fan-out of `.claude/skills/analyze-deck.md`
("Running this at scale"). You research and DRAFT; you do NOT edit `src/` or `cards.json`
(a single integrator applies all drafts serially later). Read-only on the repo.

Repo: /workspaces/MagicDeckTester (primary checkout, branch feature/control-mode = the duel/control
main branch). Read code there. Deck: given in your prompt.

## Steps
1. Fetch the card's oracle data from Scryfall:
   `curl -s "https://api.scryfall.com/cards/named?exact=<url-encoded name>"` (one request; keep the JSON
   in your own context; mana_cost, type_line, oracle_text, power/toughness, keywords). Generic client;
   send nothing about the user.
2. Read `.claude/skills/mtg-rules.md` (rules + card-implementation mode) and the relevant parts of
   `.claude/skills/analyze-deck.md` (2a-2d-bis, 2c-ter viewer buckets).
3. Study how the engine ALREADY models the closest existing cards, in both goldfish and the 1v1 duel /
   control mode. Counterspells already in cards.json: Counterspell, Memory Lapse, Remand, Drown in the
   Loch, Siren Stormtamer, Vodalian Hexcatcher, Mausoleum Wanderer. Duel stack/priority/response design:
   docs/design/duel-stack-priority.md, docs/design/control-searched-decisions.md,
   docs/design/control-scoring-mode.md, src/ai/OpponentResponses.cpp, src/duel/DuelRunner.cpp, and the
   card-param structs (grep `CardParams`, `EffectHandler`, how `parameters` in cards.json map to code).
   Use grep with targeted line ranges; never dump huge files.
4. Classify the tier (2c escalation ladder): Tier 1 = data only (cards.json params reuse existing code);
   Tier 2 = small new param/handler; Tier 3 = new mechanic; Tier 4 = genuinely out of engine scope
   (only then may anything be deferred, with a bracket note).
   Partial implementations are bugs: every oracle clause that can affect a game must be modelled, in
   the duel/control mode especially (this is a 1v1 control deck: counters, card draw, flash, ETB
   recursion, alternative costs and modal spells all matter).
5. Second-main relevance (2c-bis) and the play-viewer decisions (2c-ter): every choice a human would
   make (modes, targets, which card to recast, pitch card for Force of Will, X, etc.) and its bucket.
6. Goldfish note: in goldfish the passive opponent casts no spells, so a counterspell may be a faithful
   dead draw (as Memory Lapse is). Say how the card behaves in goldfish AND in the duel.

## Output
Write your draft as JSON to `logs/control-decks/<Deck>/<card-slug>.json` (Write tool; the directory may
need creating via the Write tool's path) with:
`{name, scryfall:{mana_cost,type_line,oracle_text,pt}, tier, goldfish_behaviour, duel_behaviour,
cards_json_entry:{...full proposed entry in the existing cards.json schema...},
cpp_changes:[{file, function_or_struct, what, why}], viewer_decisions:[{choice, bucket, wiring}],
search_decisions:[{decision, how searched}], tests:[{what, fails_without}], deferrals:[{clause, why_tier4}],
shared_with:[other cards in this deck needing the same mechanic], risks:[...]}`
Then return a SHORT report (<= 25 lines): tier, the mechanic(s) needed, shared infrastructure with
other cards, the draft path, and any genuine question for the USER (card facts only the user knows;
ambiguous rulings). No code edits.

## Rules
- No `cd X && ...` compounds; no rm; no builds; no timeouts; never pgrep -f.
- Never touch references/. Never commit or push.
- No greedy pick inside the search window: a decision with several legal options is SEARCHED; heuristics
  only restrict/order options in a DecisionProvider. "Do nothing" is always an option.
- Keep your context lean (targeted reads). If you pass ~250K tokens, write what you have and stop.

## Several decks (added 2026-12-24)
Decks in this fan-out: Counterspells, Atemsis, Boros Control, Crucible, Swamps (all 1v1 control decks, all also
played in goldfish). Before you start, `ls logs/control-decks/*/` and read any draft of the same or a closely
related card (another deck may already have researched a shared mechanic: modal spells, flash, graveyard casting,
discard, board wipes, planeswalkers). Reuse, don't duplicate; name the shared mechanic in `shared_with`.
Several cards may be assigned to you together: write one JSON file per card.
Planeswalkers: check how existing planeswalkers are modelled (grep cards.json for "Planeswalker"; e.g. Kiora,
Nicol Bolas, Chandra) in goldfish and the duel (loyalty, attacks on planeswalkers, burn at planeswalkers).

## Batch 3 (added 2026-12-24 later)
More decks: Isochron, Madness, Blue Lifegain, Artifact Destruction, Red Land Destruction. Write each card's draft
under the deck named in your prompt (`logs/control-decks/<Deck>/`). Where a card is in several decks, the prompt
names them all: cover every deck's use in ONE draft (put the other decks in `shared_with`). Already researched
and NOT to redo: Isochron Scepter + Orim's Chant (Boros Control drafts), Strip Mine (Crucible draft). Read those
when your card interacts with them (Scepter imprints, land destruction).

## Batch 4 (added 2026-12-24, last set)
More decks: Arcane, Grandeur, Humility, Pinger, Reduce Cost Sorceries, Wizards (no sideboards). Already drafted or
being drafted elsewhere, NOT to redo: Indatha Triome (Crucible), Ketria Triome (Isochron agent, under Artifact
Destruction), Dimir Aqueduct (Blue Lifegain), Farewell (Boros Control), Mind Twist + Thoughtseize (Swamps). Read those
drafts when your card interacts with them. Drafts from batch 3 may still be appearing: `ls logs/control-decks/*/`
again before you finish.
