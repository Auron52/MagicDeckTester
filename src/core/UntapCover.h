#pragma once
// THE FACE-UNTAPPER BIT of GameState::deck_untap_cover (bit 15, outside the five 3-bit colour fields packed by
// UntapCoverAt / UntapCoverMin in GameState.h; the name kUntapCoverAtWill is historical). Set when EVERY same-phase mana
// untapper in the deck is a land-untapping mana creature whose untap the engine models as a MANA FACE (Arbor Elf,
// Voyaging Satyr: mana_requires_land_subtype -- "untap target Forest" priced as the Forest's yield, tapped in the very
// payment that uses it). Such an untap never happens on its own in a line: it is one more way to pay, so the engine's
// (source tapped + its float) is never worth more than (source untapped) -- the refine's no-trade rule protects
// nothing. Every other untapper clears it: an enter trigger (Cloud of Faeries, Peregrine Drake, Hidden Strings),
// Reality Spasm's X, Seedcradle Witch's pump, and the separately activated ones (Wirewood Lodge, Staff of Domination,
// Galvanic Alchemist's grant, Crab Umbra) -- a line can over-tap a source and THEN untap it (an Archdruid's {G}{G}{G}
// under Lodge's {G} is the Archdruid back up plus {G}{G}), which the paid-untapper cover already narrows per source.
// Triple Triad's owned untapper model (triad_rules_observable) keeps the rule too (ManaOracle.cpp RefineNoTrade).
// Stamped in StampDeckTraits (GoldFishRunner.cpp); an unstamped board (0) keeps the rule.
#include <cstdint>
#include "GameState.h"

constexpr std::uint16_t kUntapCoverAtWill = 0x8000;
inline bool UntapCoverAtWill(std::uint16_t cover) { return (cover & kUntapCoverAtWill) != 0; }
// UntapCoverMin, the at-will bit kept only while both covers carry it (every untapper binds).
inline std::uint16_t UntapCoverMinAtWill(std::uint16_t a, std::uint16_t b)
{ return static_cast<std::uint16_t>(UntapCoverMin(a, b) | (a & b & kUntapCoverAtWill)); }
