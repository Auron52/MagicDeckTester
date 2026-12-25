import sys
p = sys.argv[1]
s = open(p).read()
anchor = '''inline bool NissaAnimateTargetLegal(const GameState& s, int controller, const Permanent& q)
{
    return q.controller_index == controller && q.card.IsLand() && !q.card.IsCreature() && !q.is_animated
        && SpellCanTargetPermanent(s, controller, q);
}
'''
assert s.count(anchor) == 1
new = anchor + '''
// P16 Karn, the Great Creator +1: "up to one target noncreature artifact" -- either side's, an artifact NOW (a
// Mycosynth Lattice / Liquimetal grant counts: the type statics are applied to the card), not a creature now, and
// targetable by Karn's controller (hexproof / shroud / protection: SpellCanTargetPermanent, the ability's source
// being a colourless walker). DUEL (DEFERRED, disclosed in the card's oracle bracket): an OPPOSING permanent in a
// duel side's state is a PROJECTION (number >= kDuelProjectionBase), and an animation applied to it never crosses
// to the owner's process until the walker loyalty-crossing work (W3) lands -- so it is not offered there.
inline bool KarnAnimateTargetLegal(const GameState& s, int controller, const Permanent& q)
{
    if (!q.card.HasType(CardType::Artifact) || q.card.IsCreature() || q.is_animated) { return false; }
    if (q.controller_index != controller && IsDuelProjectionNumber(q.card.m_number)) { return false; }
    return SpellCanTargetPermanent(s, controller, q);
}

// P16 Karn, the Great Creator -2: the face-up artifact cards `controller` OWNS in exile. The shared exile zone
// records no owner, so ownership is read off the per-copy number bands: our deck's cards are numbered below the
// passive opponent's (opponentdeck::kNumberBase) and every duel projection is at or above kDuelProjectionBase;
// tokens cease to exist in exile (CR 111.7). A card exiled under an encoding that reuses m_staged_expiry (Skyclave
// Apparition / Champion links), and a staged impulse card, are skipped: a linked exile has its own return
// bookkeeping, and a staged card lives in the hand. Only player 0 owns a number band (each duel side is player 0 in
// its own state), so another controller reads the sideboard alone.
inline bool KarnOwnExileArtifact(const Card& c, int controller)
{
    if (controller != 0) { return false; }
    if (c.m_number <= 0 || c.m_number >= opponentdeck::kNumberBase) { return false; }
    if (c.m_number >= GameState::kFirstTokenNumber && c.m_number < opponentdeck::kNumberBase
        && false) { return false; }
    if (c.m_is_staged || c.m_staged_expiry != 0) { return false; }
    const CardDefinition* cd = CardDatabase::Instance().LookupCached(c);
    return cd != nullptr && cd->card.HasType(CardType::Artifact);
}

// The -2's SEARCHED pins, in a fixed order: the decline (empty: "you may"), then one per DISTINCT artifact NAME in the
// sideboard (the wish toolbox -- USER Q4 default: reachable in goldfish and duel, each copy consumed), then one per
// distinct artifact name we own face-up in exile ("EX:<name>"; a name in both zones gets both pins: taking the exile
// copy keeps the sideboard copy for a later wish, which is a list-level argument the search prices, not an
// identity). Copies of one name are an exact identity fold (the same card into the same hand).
inline std::vector<std::string> KarnWishPins(const GameState& s, int controller)
{
    std::vector<std::string> out;
    out.emplace_back();
    const Player& ap = s.players[static_cast<std::size_t>(controller)];
    auto add = [&](const std::string& pin)
    { if (std::find(out.begin(), out.end(), pin) == out.end()) { out.push_back(pin); } };
    for (const Card& c : ap.sideboard)
    {
        const CardDefinition* cd = CardDatabase::Instance().LookupCached(c);
        if (cd != nullptr && cd->card.HasType(CardType::Artifact)) { add(c.m_name.str()); }
    }
    for (const Card& c : s.exile)
    { if (KarnOwnExileArtifact(c, controller)) { add("EX:" + c.m_name.str()); } }
    return out;
}

// Resolve the -2 on its pin: ONE matching card moves into the hand (HandEntryReason::Tutor -- it is new material, the
// arming diff sees it), no shuffle (neither zone is a library). A pin whose card is gone by resolution (a Living
// Wish in the same plan took the singleton) does nothing; the loyalty stays paid. The revealed card is public (it
// is shown); a sideboard card is consumed for the rest of the game (Player::sideboard is per-game state).
inline void ResolveKarnWish(GameState& s, int controller, const std::string& pin, const std::string& walker)
{
    if (pin.empty()) { return; }
    Player& ap = s.players[static_cast<std::size_t>(controller)];
    const bool from_exile = pin.rfind("EX:", 0) == 0;
    const std::string name = from_exile ? pin.substr(3) : pin;
    if (from_exile)
    {
        for (std::size_t i = 0; i < s.exile.size(); ++i)
        {
            if (s.exile[i].m_name.str() != name || !KarnOwnExileArtifact(s.exile[i], controller)) { continue; }
            Card c = s.exile[i];
            s.exile.erase(s.exile.begin() + static_cast<std::ptrdiff_t>(i));
            EnterHand(s, controller, std::move(c), HandEntryReason::Tutor);
            break;
        }
    }
    else
    {
        bool moved = false;
        for (std::size_t i = 0; i < ap.sideboard.size(); ++i)
        {
            if (ap.sideboard[i].m_name.str() != name) { continue; }
            const CardDefinition* cd = CardDatabase::Instance().LookupCached(ap.sideboard[i]);
            if (cd == nullptr || !cd->card.HasType(CardType::Artifact)) { continue; }
            Card c = ap.sideboard[i];
            ap.sideboard.erase(ap.sideboard.begin() + static_cast<std::ptrdiff_t>(i));
            EnterHand(s, controller, std::move(c), HandEntryReason::Tutor);
            moved = true;
            break;
        }
        if (!moved) { return; }
    }
    if (g_play_event_sink && !g_tap_speculating)
    {
        EmitPlayEvent(s.turn_number, "tutor",
                      "\\xF0\\x9F\\x94\\x8D " + name + " -- put into hand from "
                      + (from_exile ? "exile" : "outside the game") + " (" + walker + " -2)");
    }
}
'''
s = s.replace(anchor, new)
open(p, 'w').write(s)
