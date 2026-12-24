# Cipher deck analysis ledger

- Objective: analyze `decks/Cipher/Cipher.cod` (`.claude/skills/analyze-deck.md`, all stages). Mulligan profile and value leaf are not part of it.
- Tree: worktree `.claude/worktrees/cipher`, branch `cipher-analysis` (off `phase-1-2-deck-analyzer`). Scratch: `logs/cipher/`.
- Deck (60): 4 Hidden Strings, 4 Stolen Identity, 4 Hands of Binding, 4 Last Thoughts, 4 Invisible Stalker, 4 Silhana Ledgewalker, 1 Venomthrope, 4 Sentinel Tower, 4 Aetherflux Reservoir, 4 Ponder, 4 Wild Growth, 3 Island, 1 Forest, 4 Simic Growth Chamber, 2 Breeding Pool, 4 Botanical Sanctum, 4 Misty Rainforest, 2 Scalding Tarn.
- New cards (8): Hidden Strings, Stolen Identity, Hands of Binding, Last Thoughts, Invisible Stalker, Venomthrope, Sentinel Tower, Aetherflux Reservoir.

## Design

- **Encode:** `GameState::cipher_links` (exiled card, host creature number), folded into every state key through `CipherKey()`. `EncodeCipherCard` runs at the zone move in both worlds (Last Thoughts: before its draw breakpoint).
- **Copies:** `FireCombatDamageCipher` (both combat paths) really casts a copy of each card encoded on a connecting creature. Copy makers resolve first.
- **Stolen Identity's target is searched:** one cast variant per target from hand, and the combat-time pin (`Plan::combat_dig_choice`, a rank into `CopyTokenCandidates`) for encoded copies.
- **Cast triggers:** Tower and Reservoir in `FireOnCastTriggers`. `GameState::is_casts_this_turn` counts instants and sorceries, tracked only for decks with this shell.
- **Second main:** always on for a `cipher` deck.
- **Provider:** `CipherProvider`, routed on `cipher` or Tower's param, above EldraziFlicker.

## To disclose (Stage 6a)

- Reservoir's 50-life ability fires by itself the moment it wins; it is never offered otherwise.
- Tower damage always goes to the opponent's face.
- Encode always happens, on a creature that can attack this turn when there is one. Copies are always cast.
- Hidden Strings untaps the two highest-yield lands (a human picks any two permanents).
- Copy targets: Tower, Reservoir, and only the largest creature.
- Inert: hexproof, unblockable, flying, deathtouch, and Hands of Binding's tap.

## Status

- 2026-12-24: engine code, card data, provider, viewer prompts and `test/unit/test_cipher.cpp` written; first build running (`logs/cipher/build1.log`).
- Next: unit tests, coverage-only, cost and field audits, provider audit, profile, regression rows, Stage 5 verification, landing.
