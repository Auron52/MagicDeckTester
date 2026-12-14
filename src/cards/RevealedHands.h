#pragma once
// "YOUR OPPONENTS PLAY WITH THEIR HANDS REVEALED." (Telepathy; cards.json parameter opponents_play_with_hands_revealed).
//
// CR 400.2 / 402.3: a hand is a hidden zone; a static that reveals it makes its contents public information for as long
// as the static applies (Telepathy is a static ability of a permanent: it applies while the permanent is on the
// battlefield, CR 611.3a, and affects every opponent of its controller). It changes no game action, so goldfish and
// control play never read it. Its one reader is the duel's NON-CLAIRVOYANT model (docs/design/duel-nc.md 7.5): a side
// whose opponent controls such a permanent KNOWS that side's hand, so a determinisation of that side's hidden zones keeps
// the hand as it is and samples only the library (DuelChannel.cpp DeterminiseSample / HiddenLibrary).
//
// The names are filled once while the card database loads (CardDatabase.cpp) and only read afterwards. A side table rather
// than a CardParams field: the static is information for the duel layer only, and CardParams sits in every translation
// unit's precompiled header.
#include <string>

struct Card;

namespace revealed_hands
{
// The card (a real permanent, or the other side's projection of one: "<name> (opp)") has the static.
bool RevealsOpponentHands(const Card& c);
// CardDatabase load: `name` carries opponents_play_with_hands_revealed.
void Note(const std::string& name);
// Any card in the database has it (a cheap early-out for the readers).
bool Any();
}
