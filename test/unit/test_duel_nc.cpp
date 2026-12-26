// NON-CLAIRVOYANT DUELS (USER 2026-12-10; docs/design/duel-nc.md). "You can't play fairly vs the opponent unless you
// hide your library." and "Beyond any cards you actually know like those that were revealed by Ponder or other effects
// and those that we put back with Brainstorm etc."
//
//   * nclib::BlindCopy is the one primitive every duel NC site reads through (the blind search's View, the mulligan's
//     trial games, the resolution choosers, the duel scratch scorers): its library depends on the UNSEEN MULTISET and
//     the key, never on the unseen order, and the shuffle salts are re-keyed.
//   * Known positions survive it: a Ponder keep, a Brainstorm put-back, the known bottom. A draw consumes the known top;
//     a shuffle erases every known position.
//   * Per site class, a decision is invariant to permuting the side's own unseen library: the turn search (TakeTurn),
//     a reveal's outcome chooser (a scry) and the draw-spell chooser (Ponder).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"
#include "duel/DuelWire.h"

#include <algorithm>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace duel
{
wire::json PublicScalarsOf(const GameState& s);
wire::json PublicHandStampsOf(const GameState& s, bool known, bool reveal_hand);
void ApplyPublicHandStamps(GameState& s, const wire::json& j, bool hand_revealed);
}

namespace
{
void EnsureCardsNc()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CardNc(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c     = d->card;
    c.m_number = number;
    return c;
}

// A 24-card library of mixed names, distinct numbers 1000.., top first; `perm_seed` != 0 permutes positions >= `from`
// (the unseen region) with a fixed generator, so two calls differ only in the unseen order.
std::vector<Card> LibCardsNc(std::uint64_t perm_seed, int from)
{
    static const char* kNames[] = { "Forest", "Island", "Elvish Mystic", "Llanowar Elves", "Lightning Bolt", "Mountain" };
    std::vector<Card> v;
    for (int i = 0; i < 24; ++i) { v.push_back(CardNc(kNames[i % 6], 1000 + i)); }
    if (perm_seed != 0)
    {
        std::uint64_t x = perm_seed;
        for (int i = static_cast<int>(v.size()) - 1; i > from; --i)
        {
            x = x * 6364136223846793005ull + 1442695040888963407ull;
            const int j = from + static_cast<int>((x >> 33) % static_cast<std::uint64_t>(i - from + 1));
            std::swap(v[static_cast<std::size_t>(i)], v[static_cast<std::size_t>(j)]);
        }
    }
    return v;
}

GameState StateNc(const std::vector<std::string>& hand, std::uint64_t perm_seed, int from = 0)
{
    EnsureCardsNc();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 2;
    s.game_seed           = 77;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    int num = 100;
    for (const std::string& n : hand) { s.players[0].hand.push_back(CardNc(n, num++)); }
    const std::vector<Card> v = LibCardsNc(perm_seed, from);
    s.players[0].library.assign(v.begin(), v.end());
    return s;
}

std::vector<int> NumbersNc(const Library& lib)
{
    std::vector<int> out;
    for (std::size_t i = 0; i < lib.size(); ++i) { out.push_back(lib.RawAt(i).m_number); }
    return out;
}

// The blind search on this thread for the scope (a duel side with SideConfig::nc sets exactly this).
struct BlindOnNc
{
    long long saved;
    BlindOnNc() : saved(gamesetup::t_setup.blind_salt) { gamesetup::t_setup.blind_salt = 1; }
    ~BlindOnNc() { gamesetup::t_setup.blind_salt = saved; }
};

void ResolveAllNc(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

std::vector<std::string> BoardNamesNc(const GameState& s)
{
    std::vector<std::string> out;
    for (const Permanent& p : s.battlefield) { out.push_back(p.card.m_name.str() + (p.tapped ? "*" : "")); }
    std::sort(out.begin(), out.end());
    return out;
}
}   // namespace

TEST_CASE("duel NC: a blind copy depends on the unseen multiset, never on the unseen order")
{
    GameState a = StateNc({}, 0);
    GameState b = StateNc({}, 0x5EEDull);
    REQUIRE(NumbersNc(a.players[0].library) != NumbersNc(b.players[0].library));   // the orders really differ
    nclib::BlindCopy(a, 12345);
    nclib::BlindCopy(b, 12345);
    CHECK(NumbersNc(a.players[0].library) == NumbersNc(b.players[0].library));
    // The salts are re-keyed away from the real (small) ones, identically for both.
    CHECK(a.shuffle_salt == b.shuffle_salt);
    CHECK((a.shuffle_salt >> 62) == 1u);
    CHECK(a.shuffle_salt_search == a.shuffle_salt);
    // A different key is a different sample.
    GameState c = StateNc({}, 0);
    nclib::BlindCopy(c, 999);
    CHECK(NumbersNc(c.players[0].library) != NumbersNc(a.players[0].library));
}

// The OTHER side's hidden zones (the coordinator's 2026-12-10 addition: the forecast and the FoV probes determinise the
// opponent's hand + library). Under NC the sample is a function of the hidden MULTISET and the seed only, and the
// owner's private stacked-top knowledge is gone; off, it reads the real order (the control: the test has power).
TEST_CASE("duel NC: determinising the opponent's hidden zones never reads their real order")
{
    const auto make = [](std::uint64_t perm)
    {
        GameState s = StateNc({}, 0);
        std::vector<Card> pool = LibCardsNc(perm, 0);   // the opponent's hand (first 5) + library, in some order
        Player& o = s.players[1];
        for (int i = 0; i < 5; ++i) { o.hand.push_back(pool[static_cast<std::size_t>(i)]); }
        o.library.assign(pool.begin() + 5, pool.end());
        s.top_stacked_turn = 2;
        s.top_stacked_card_number = o.library.RawAt(0).m_number;
        return s;
    };
    const auto hidden = [](const GameState& s)
    {
        std::vector<int> v;
        for (const Card& c : s.players[1].hand) { v.push_back(c.m_number); }
        v.push_back(-1);
        for (int x : NumbersNc(s.players[1].library)) { v.push_back(x); }
        return v;
    };
    GameState a = make(0), b = make(0xABCDEFull);
    REQUIRE(hidden(a) != hidden(b));   // the real arrangements differ
    {
        const bool saved = duel::t_nc_canon;
        duel::t_nc_canon = false;
        GameState a0 = a, b0 = b;
        duel::Determinise(a0, 1, 4242);
        duel::Determinise(b0, 1, 4242);
        CHECK(hidden(a0) != hidden(b0));   // cand11's determinisation reads the real order
        duel::t_nc_canon = true;
        duel::Determinise(a, 1, 4242);
        duel::Determinise(b, 1, 4242);
        duel::t_nc_canon = saved;
    }
    CHECK(hidden(a) == hidden(b));
    CHECK(a.players[1].hand.size() == 5u);
    CHECK(a.players[1].library.size() == 19u);
    CHECK(a.top_stacked_turn == -1);
    CHECK(a.top_stacked_card_number == -1);
    // The player's own zones are untouched.
    CHECK(NumbersNc(a.players[0].library) == NumbersNc(make(0).players[0].library));
}

// THE RESPONSE WINDOW'S MODEL OF THE ACTIVE SIDE (WP10 under NC; USER 2026-12-11: "we shouldn't read the opponent's
// hand. We should, however, know how many cards they have and do some rollouts under uncertainty."). The responder
// searches its choice on NcModelOfPlayer(active): two real active sides that differ only in how their hidden cards sit
// between hand and library, and in their private plan pins, give the SAME model, so the responder's choice cannot depend
// on the real hand. The hand SIZE is kept.
TEST_CASE("duel NC: the responder's model of the active side reads only its hidden multiset, hand size and the seed")
{
    const auto make = [](std::uint64_t perm, int echo)
    {
        GameState s = StateNc({}, 0);
        std::vector<Card> pool = LibCardsNc(perm, 0);   // the active side's hidden cards in some arrangement
        Player& x = s.players[0];
        x.hand.assign(pool.begin(), pool.begin() + 6);
        x.library.assign(pool.begin() + 6, pool.end());
        s.scripted_echo = static_cast<std::int16_t>(echo);   // a private plan pin of the real side
        s.top_stacked_turn = 2;
        s.top_stacked_card_number = x.library.RawAt(0).m_number;
        return s;
    };
    const auto hidden = [](const GameState& s)
    {
        std::vector<int> v;
        for (const Card& c : s.players[0].hand) { v.push_back(c.m_number); }
        v.push_back(-1);
        for (int n : NumbersNc(s.players[0].library)) { v.push_back(n); }
        return v;
    };
    const GameState a = make(0, 3), b = make(0x1234567ull, -1);
    REQUIRE(hidden(a) != hidden(b));   // the real hands differ
    const bool canon = duel::t_nc_canon;
    const GameState ma = duel::NcModelOfPlayer(a, 0, 991), mb = duel::NcModelOfPlayer(b, 0, 991);
    CHECK(hidden(ma) == hidden(mb));
    CHECK(ma.players[0].hand.size() == 6u);   // the hand size is public and kept
    CHECK(ma.players[0].library.size() == 18u);
    CHECK(ma.scripted_echo == GameState{}.scripted_echo);   // the private pin is gone
    CHECK(ma.top_stacked_card_number == -1);
    CHECK(ma.shuffle_salt == mb.shuffle_salt);
    CHECK(nclib::IsRekeyed(ma));   // re-keyed away from the real salts
    // The model is not the real hand (the test has power), and the thread's NC flag is left as it was.
    CHECK(hidden(ma) != hidden(a));
    CHECK(duel::t_nc_canon == canon);
}

// THE ACTIVE SIDE'S PER-TURN HAND STAMPS (NcPublicHandStamps): held since main 1 (m1start_hand_mask), the main-1 cards
// declined (m1_hand) and the combat arrivals (combat_hand) name hand cards by number. Two real sides whose hands differ
// but whose stamps say the same COUNTS give the same model, stamps included; a stamp naming a public card is kept.
TEST_CASE("duel NC: the model of the active side keeps only the counts of its hand stamps")
{
    const auto make = [](std::uint64_t perm)
    {
        EnsureCardsNc();
        GameState s = StateNc({}, 0);
        std::vector<Card> pool;
        static const char* kNames[] = { "Forest", "Island", "Elvish Mystic", "Lightning Bolt" };
        for (int i = 0; i < 20; ++i) { pool.push_back(CardNc(kNames[i % 4], 10 + i)); }   // numbers 10..29
        std::uint64_t x = perm;
        for (int i = 19; i > 0 && perm != 0; --i)
        {
            x = x * 6364136223846793005ull + 1442695040888963407ull;
            std::swap(pool[static_cast<std::size_t>(i)], pool[static_cast<std::size_t>((x >> 33) % (i + 1))]);
        }
        Player& p = s.players[0];
        p.hand.assign(pool.begin(), pool.begin() + 5);
        p.library.assign(pool.begin() + 5, pool.end());
        // Held since main 1: the first four hand cards and public card 3 (since played); the fifth arrived in combat.
        s.m1start_hand_mask[0] = s.m1start_hand_mask[1] = 0;
        for (int i = 0; i < 4; ++i) { s.m1start_hand_mask[0] |= 1ULL << p.hand[static_cast<std::size_t>(i)].m_number; }
        s.m1start_hand_mask[0] |= 1ULL << 3;
        s.m1start_hand_turn = s.TurnSeq();
        // The first main-2 stager found three held cards plus a public land.
        for (int i = 0; i < 3; ++i) { s.m2_prestaged_mask[0] |= 1ULL << p.hand[static_cast<std::size_t>(i)].m_number; }
        s.m2_prestaged_mask[0] |= 1ULL << 3;
        s.m2_stage_turn = s.TurnSeq();
        s.m1_hand[0] = p.hand[1].m_number;   // a hidden card declined at main 1
        s.m1_hand[1] = 3;                      // a public one
        s.m1_hand_n = 2;
        s.m1_hand_turn = s.TurnSeq();
        s.combat_hand = { static_cast<std::uint8_t>(p.hand[4].m_number), 0 };
        s.combat_hand_turn = static_cast<std::int16_t>(s.TurnSeq());
        s.players[0].first_draw_card_number_this_turn = p.hand[0].m_number;
        return s;
    };
    const GameState a = make(0), b = make(0x9E3779B9ull);
    REQUIRE(a.players[0].hand[0].m_number != b.players[0].hand[0].m_number);   // the real hands differ
    REQUIRE(a.m1start_hand_mask[0] != b.m1start_hand_mask[0]);
    REQUIRE(a.m2_prestaged_mask[0] != b.m2_prestaged_mask[0]);
    const GameState ma = duel::NcModelOfPlayer(a, 0, 4711), mb = duel::NcModelOfPlayer(b, 0, 4711);
    CHECK(ma.m1start_hand_mask[0] == mb.m1start_hand_mask[0]);
    CHECK(ma.m2_prestaged_mask[0] == mb.m2_prestaged_mask[0]);
    CHECK(ma.m1_hand == mb.m1_hand);
    CHECK(ma.combat_hand == mb.combat_hand);
    CHECK(ma.players[0].first_draw_card_number_this_turn == 1);
    CHECK(mb.players[0].first_draw_card_number_this_turn == 1);
    const std::vector<Card>& h = ma.players[0].hand;
    REQUIRE(h.size() == 5u);
    int held = 0;
    for (const Card& c : h) { held += ma.HeldSinceMain1(c) ? 1 : 0; }
    CHECK(held == 4);                                             // the count is kept, on the model's own cards
    CHECK((ma.m1start_hand_mask[0] >> 3 & 1ULL) == 1ULL);         // the public bit stays
    CHECK((ma.m2_prestaged_mask[0] >> 3 & 1ULL) == 1ULL);         // a public land stays too
    int prestaged = 0;
    for (const Card& c : h)
    { prestaged += ((ma.m2_prestaged_mask[c.m_number >> 6] >> (c.m_number & 63)) & 1ULL) != 0; }
    CHECK(prestaged == 3);                                       // hidden count follows the sampled hand
    CHECK(ma.m1_hand_n == 1);                                     // which hidden card was declined is not known
    CHECK(ma.m1_hand[0] == 3);
    CHECK(ma.combat_hand[0] == h.back().m_number);                // one combat arrival, named on the model's hand
    CHECK(ma.combat_hand[1] == 0);
}

TEST_CASE("duel NC: public scalar export drops private plan pins like the in-process model")
{
    GameState a = StateNc({ "Forest", "Island" }, 0);
    GameState b = a;
    a.scripted_echo = 3;
    a.scripted_tectonic_keep = 7;
    a.scripted_attack_put = 2;
    b.scripted_echo = 9;
    b.scripted_tectonic_keep = 1;
    b.scripted_attack_put = 4;

    const duel::wire::json exported_a = duel::PublicScalarsOf(a);
    const duel::wire::json exported_b = duel::PublicScalarsOf(b);
    CHECK(exported_a == exported_b);
    const duel::wire::json& gs = exported_a.at("gs");
    CHECK(gs.at("scripted_echo").get<int>() == GameState{}.scripted_echo);
    CHECK(gs.at("scripted_tectonic_keep").get<int>() == GameState{}.scripted_tectonic_keep);
    CHECK(gs.at("scripted_attack_put").get<int>() == GameState{}.scripted_attack_put);
    CHECK(gs.at("turn_number").get<int>() == a.turn_number);
    CHECK(a.scripted_echo == 3);   // export never mutates the real state
}

TEST_CASE("duel NC: public damage counters cross the scalar wire without a private combat hand")
{
    GameState a = StateNc({ "Forest", "Island" }, 0);
    a.player_dealt_damage_this_turn = { GameState::kDealtDamage,
                                        static_cast<std::uint8_t>(GameState::kDealtDamage | GameState::kDealtNoncombatDamage) };
    a.noncombat_damage_received_this_turn = { 4, 7 };
    a.combat_hand = { 101, 102 };
    const duel::wire::json exported = duel::PublicScalarsOf(a);
    const duel::wire::json& gs = exported.at("gs");
    CHECK(gs.at("player_dealt_damage_this_turn") == duel::wire::json::array({ 1, 3 }));
    CHECK(gs.at("noncombat_damage_received_this_turn") == duel::wire::json::array({ 4, 7 }));
    CHECK_FALSE(gs.contains("combat_hand"));
    CHECK_FALSE(gs.contains("m1_hand"));

    GameState b = a;
    b.combat_hand = { 103, 104 };
    CHECK(duel::PublicScalarsOf(a) == duel::PublicScalarsOf(b));
}

TEST_CASE("duel NC: private stack riders and the transient dies-tuck pin stay out of the responder model")
{
    GameState a = StateNc({ "Forest", "Island" }, 0);
    GameState b = a;
    StackEntry e{};
    e.type = StackEntry::EntryType::Spell;
    e.source = a.players[0].hand[0];
    e.controller_index = 0;
    e.chosen_x = 3;
    e.ponder_keep = 1;
    e.tutor_target = "Island";
    e.scry_pin = 2;
    e.dies_tuck = 1;
    a.stack.push_back(e);
    e.ponder_keep = 0;
    e.tutor_target = "Forest";
    e.scry_pin = 0;
    e.dies_tuck = 2;
    b.stack.push_back(e);
    a.dies_tuck_pin = 1;
    b.dies_tuck_pin = 2;
    const GameState ma = duel::NcModelOfPlayer(a, 0, 991);
    const GameState mb = duel::NcModelOfPlayer(b, 0, 991);
    REQUIRE(ma.stack.size() == 1);
    REQUIRE(mb.stack.size() == 1);
    CHECK(ma.stack[0].ponder_keep == mb.stack[0].ponder_keep);
    CHECK(ma.stack[0].tutor_target == mb.stack[0].tutor_target);
    CHECK(ma.stack[0].scry_pin == mb.stack[0].scry_pin);
    CHECK(ma.stack[0].dies_tuck == mb.stack[0].dies_tuck);
    CHECK(ma.stack[0].chosen_x == 3);
    CHECK(ma.dies_tuck_pin == GameState{}.dies_tuck_pin);
    CHECK(mb.dies_tuck_pin == GameState{}.dies_tuck_pin);
    CHECK(duel::PublicScalarsOf(a).at("gs").at("dies_tuck_pin") == 0);
    CHECK(duel::PublicScalarsOf(a) == duel::PublicScalarsOf(b));
    CHECK(a.stack[0].tutor_target == "Island");
    CHECK(b.stack[0].tutor_target == "Forest");
    // State patches carry the complete entry so the authoritative state keeps its rider.
    GameState pre = a;
    pre.stack.clear();
    CHECK(duel::WindowPatchCheck(pre, a, true).empty());
}

TEST_CASE("duel NC: the modeled player's face-down identities are hidden")
{
    GameState s = StateNc({}, 0);
    Permanent a, b;
    a.card = CardNc("Den Protector (Face-down)", 77);
    a.owner_index = a.controller_index = 0;
    b.card = CardNc("Blistering Firecat (Face-down)", 88);
    b.owner_index = b.controller_index = 1;
    s.battlefield = { a, b };

    StackEntry sa, sb;
    sa.type = sb.type = StackEntry::EntryType::Spell;
    sa.source = a.card;
    sa.controller_index = 0;
    sa.face_up_on_resolve = true;
    sb.source = b.card;
    sb.controller_index = 1;
    sb.face_up_on_resolve = true;
    s.stack = { sa, sb };

    const GameState m = duel::NcModelOfPlayer(s, 0, 991);
    CHECK(m.battlefield[0].card.m_name.str() == "Face-down creature");
    CHECK(m.battlefield[1].card.m_name.str() == "Blistering Firecat (Face-down)");
    CHECK(m.stack[0].source.m_name.str() == "Face-down creature");
    CHECK_FALSE(m.stack[0].face_up_on_resolve);
    CHECK(m.stack[1].source.m_name.str() == "Blistering Firecat (Face-down)");
    CHECK(m.stack[1].face_up_on_resolve);
    CHECK(s.battlefield[0].card.m_name.str() == "Den Protector (Face-down)");
}

TEST_CASE("duel NC: a face-down Morph identity cannot change the blind hidden hand")
{
    GameState a = StateNc({ "Den Protector" }, 0);
    a.players[0].library = Library{};
    Permanent face;
    face.card = CardNc("Blistering Firecat (Face-down)", 77);
    face.owner_index = face.controller_index = 0;
    a.battlefield = { face };

    GameState b = a;
    b.players[0].hand[0] = CardNc("Blistering Firecat", 100);
    b.battlefield[0].card = CardNc("Den Protector (Face-down)", 77);
    const GameState ma = duel::NcModelOfPlayer(a, 0, 991);
    const GameState mb = duel::NcModelOfPlayer(b, 0, 991);
    REQUIRE(ma.players[0].hand.size() == 1);
    REQUIRE(mb.players[0].hand.size() == 1);
    CHECK(ma.players[0].hand[0].m_name.str() == mb.players[0].hand[0].m_name.str());
    CHECK(ma.battlefield[0].card.m_name.str() == "Face-down creature");
    CHECK(mb.battlefield[0].card.m_name.str() == "Face-down creature");
    CHECK(a.players[0].hand[0].m_name.str() == "Den Protector");
    CHECK(b.players[0].hand[0].m_name.str() == "Blistering Firecat");
    std::set<std::string> possible;
    for (std::uint64_t seed = 1; seed <= 16; ++seed)
    { possible.insert(duel::NcModelOfPlayer(a, 0, seed).players[0].hand[0].m_name.str()); }
    const std::set<std::string> expected{ "Blistering Firecat", "Den Protector" };
    CHECK(possible == expected);

    // A library reader sees the same unknown card distribution, too.
    GameState ca = a, cb = b;
    ca.players[0].library.push_back(ca.players[0].hand[0]);
    cb.players[0].library.push_back(cb.players[0].hand[0]);
    ca.players[0].hand.clear();
    cb.players[0].hand.clear();
    struct CanonGuard
    {
        bool old = duel::t_nc_canon;
        CanonGuard() { duel::t_nc_canon = true; }
        ~CanonGuard() { duel::t_nc_canon = old; }
    } canon_guard;
    const std::vector<Card> la = duel::HiddenLibrary(ca, 991), lb = duel::HiddenLibrary(cb, 991);
    REQUIRE(la.size() == 1);
    REQUIRE(lb.size() == 1);
    CHECK(la[0].m_name.str() == lb[0].m_name.str());
}

TEST_CASE("duel NC: a face-down Morph known from a reveal keeps its identity")
{
    GameState s = StateNc({ "Den Protector" }, 0);
    s.players[0].library = Library{};
    Permanent known;
    known.card = CardNc("Blistering Firecat (Face-down)", 77);
    known.card.m_public_known = true;
    known.owner_index = known.controller_index = 0;
    s.battlefield = { known };
    for (std::uint64_t seed = 1; seed <= 16; ++seed)
    {
        const GameState m = duel::NcModelOfPlayer(s, 0, seed);
        REQUIRE(m.battlefield.size() == 1);
        REQUIRE(m.players[0].hand.size() == 1);
        CHECK(m.battlefield[0].card.m_name.str() == "Blistering Firecat (Face-down)");
        CHECK(bool(m.battlefield[0].card.m_public_known));
        CHECK(m.players[0].hand[0].m_name.str() == "Den Protector");
    }
}

TEST_CASE("duel NC: the responder model clears non-scalar private plan choices")
{
    GameState a = StateNc({ "Forest", "Island" }, 0);
    GameState b = a;
    a.scripted_mihail_pay_choice.Pin(2);
    a.scripted_mihail_pay_choice.bits[0] = 1;
    b.scripted_mihail_pay_choice.Pin(1);
    b.scripted_mihail_pay_choice.bits[0] = 0;
    a.scripted_boundary_dredge = { 101, 102 };
    b.scripted_boundary_dredge = { 103 };
    a.scripted_prophets_sac = { 1, 2 };
    b.scripted_prophets_sac = { -2 };
    a.scripted_combat_reflect = { 201, 202 };
    b.scripted_combat_reflect = { 203 };
    const GameState ma = duel::NcModelOfPlayer(a, 0, 991);
    const GameState mb = duel::NcModelOfPlayer(b, 0, 991);
    CHECK_FALSE(ma.scripted_mihail_pay_choice.IsPinned());
    CHECK(ma.scripted_mihail_pay_choice.bits.empty());
    CHECK(ma.scripted_mihail_pay_choice.SpareWord() == 0);
    CHECK(ma.scripted_boundary_dredge.empty());
    CHECK(ma.scripted_prophets_sac.empty());
    CHECK(ma.scripted_combat_reflect.empty());
    CHECK_FALSE(mb.scripted_mihail_pay_choice.IsPinned());
    CHECK(mb.scripted_boundary_dredge.empty());
    CHECK(mb.scripted_prophets_sac.empty());
    CHECK(mb.scripted_combat_reflect.empty());
    CHECK(a.scripted_mihail_pay_choice.IsPinned());
    CHECK(a.scripted_boundary_dredge.size() == 2);
    CHECK(a.scripted_prophets_sac.size() == 2);
    CHECK(a.scripted_combat_reflect.size() == 2);
}

TEST_CASE("duel NC: split hand stamps respect a viewer's Telepathy and remap only hidden cards")
{
    GameState real = StateNc({ "Forest", "Island", "Elvish Mystic", "Lightning Bolt", "Mountain" }, 0);
    std::vector<Card> lib = LibCardsNc(0, 0);
    lib[0].m_number = 120;   // a formerly held card now hidden in the library
    real.players[0].library.assign(lib.begin(), lib.end());
    const int seq = real.TurnSeq();
    real.m1start_hand_mask[1] = (1ULL << (100 - 64)) | (1ULL << (120 - 64));
    real.m1start_hand_turn = seq;
    real.m2_prestaged_mask[0] = 1ULL << 3;   // a public land
    real.m2_prestaged_mask[1] = (1ULL << (100 - 64)) | (1ULL << (120 - 64));
    real.m2_stage_turn = seq;
    real.m1_hand[0] = 100;
    real.m1_hand[1] = 102;
    real.m1_hand_n = 2;
    real.m1_hand_turn = seq;
    real.combat_hand = { 103, 0 };
    real.combat_hand_turn = static_cast<std::int16_t>(seq);

    const duel::wire::json hidden = duel::PublicHandStampsOf(real, true, false);
    const duel::wire::json revealed = duel::PublicHandStampsOf(real, true, true);
    const duel::wire::json known_off = duel::PublicHandStampsOf(real, false, true);
    CHECK(hidden.at("held_public").empty());
    CHECK(hidden.at("held_hidden_n").get<int>() == 2);
    CHECK(hidden.at("m2_public").get<std::vector<int>>() == std::vector<int>{ 3 });
    CHECK(hidden.at("m2_hidden_n").get<int>() == 2);
    CHECK(hidden.at("m1_public").empty());
    CHECK((hidden.at("combat_slots").get<std::vector<int>>() == std::vector<int>{ -1, 0 }));
    CHECK(revealed.at("held_public").get<std::vector<int>>() == std::vector<int>{ 100 });
    CHECK(revealed.at("held_hidden_n").get<int>() == 1);
    CHECK((revealed.at("m2_public").get<std::vector<int>>() == std::vector<int>{ 3, 100 }));
    CHECK(revealed.at("m2_hidden_n").get<int>() == 1);
    CHECK((revealed.at("m1_public").get<std::vector<int>>() == std::vector<int>{ 100, 102 }));
    CHECK((revealed.at("combat_slots").get<std::vector<int>>() == std::vector<int>{ 103, 0 }));
    CHECK(known_off == hidden);   // NC known-off deliberately ignores the revealed hand

    struct KnownGuard
    {
        bool old = duel::t_nc_known;
        KnownGuard() { duel::t_nc_known = true; }
        ~KnownGuard() { duel::t_nc_known = old; }
    } guard;
    GameState imported = real;
    imported.m1start_hand_mask[1] = ~0ULL;
    imported.m2_prestaged_mask[0] = imported.m2_prestaged_mask[1] = ~0ULL;
    duel::ApplyPublicHandStamps(imported, revealed, true);
    CHECK(imported.m1start_hand_mask[1] == (1ULL << (100 - 64)));
    CHECK(imported.m2_prestaged_mask[0] == (1ULL << 3));
    CHECK(imported.m2_prestaged_mask[1] == (1ULL << (100 - 64)));
    CHECK(imported.m1_hand_n == 2);
    CHECK(imported.m1_hand[0] == 100);
    CHECK(imported.m1_hand[1] == 102);
    CHECK(imported.combat_hand[0] == 103);

    GameState sampled = real;
    for (std::size_t i = 0; i < sampled.players[0].hand.size(); ++i)
    { sampled.players[0].hand[i].m_number = 105 + static_cast<int>(i); }
    duel::ApplyPublicHandStamps(sampled, hidden, false);
    CHECK(sampled.m1start_hand_mask[1] == ((1ULL << (105 - 64)) | (1ULL << (106 - 64))));
    CHECK(sampled.m2_prestaged_mask[0] == (1ULL << 3));
    CHECK(sampled.m2_prestaged_mask[1] == ((1ULL << (105 - 64)) | (1ULL << (106 - 64))));
    CHECK(sampled.m1_hand_n == 0);
    CHECK(sampled.combat_hand[0] == 109);
    CHECK(sampled.combat_hand[1] == 0);
}

TEST_CASE("duel NC: Ponder's kept-on-top cards stay known, and the draw consumes the known top")
{
    auto ponder_keep = [](GameState& s)
    {
        std::vector<Card> looked;
        for (int i = 0; i < 3; ++i) { looked.push_back(s.players[0].library.DrawTop()); }
        TopDisposition keep;
        keep.top_order = { 2, 0, 1 };
        ApplyTopDisposition(s, looked, keep, LookKind::Reorder);
    };
    GameState a = StateNc({}, 0);
    GameState b = StateNc({}, 0xA11CEull, /*from=*/3);   // same top 3, the rest in another order
    ponder_keep(a);
    ponder_keep(b);
    REQUIRE(a.players[0].library.KnownTopRun() == 3);
    const std::vector<int> kept = { 1002, 1000, 1001 };
    nclib::BlindCopy(a, 5);
    nclib::BlindCopy(b, 5);
    const std::vector<int> na = NumbersNc(a.players[0].library);
    CHECK(std::vector<int>(na.begin(), na.begin() + 3) == kept);   // known, in the order the player chose
    CHECK(na == NumbersNc(b.players[0].library));                  // and nothing below them is read
    // Ponder's draw takes the first known card; two known positions remain.
    (void)a.players[0].library.DrawTop();
    CHECK(a.players[0].library.KnownTopRun() == 2);
    nclib::BlindCopy(a, 6);
    CHECK(a.players[0].library.RawAt(0).m_number == 1000);
    CHECK(a.players[0].library.RawAt(1).m_number == 1001);
}

TEST_CASE("duel NC: Brainstorm's put-back cards stay known on top, in the order put back")
{
    auto brainstorm = [](GameState& s)
    {
        for (int i = 0; i < 3; ++i) { s.players[0].hand.push_back(s.players[0].library.DrawTop()); }
        ScriptedPutBack pin(0);
        ResolvePutBackFromHand(s, 0, 2, "Brainstorm");
    };
    GameState a = StateNc({ "Island", "Forest" }, 0);
    GameState b = StateNc({ "Island", "Forest" }, 0xB5ull, /*from=*/3);
    brainstorm(a);
    brainstorm(b);
    REQUIRE(a.players[0].library.KnownAt(0));
    REQUIRE(a.players[0].library.KnownAt(1));
    const int top0 = a.players[0].library.RawAt(0).m_number, top1 = a.players[0].library.RawAt(1).m_number;
    REQUIRE(b.players[0].library.RawAt(0).m_number == top0);
    nclib::BlindCopy(a, 17);
    nclib::BlindCopy(b, 17);
    CHECK(a.players[0].library.RawAt(0).m_number == top0);
    CHECK(a.players[0].library.RawAt(1).m_number == top1);
    CHECK(NumbersNc(a.players[0].library) == NumbersNc(b.players[0].library));
}

TEST_CASE("duel NC: a shuffle erases what was known; the known bottom stays on the bottom")
{
    // Ponder keep, then a fetch's shuffle: nothing is known any more, so the copy is the same as for a library that was
    // never looked at (same multiset, other order).
    GameState a = StateNc({}, 0);
    {
        std::vector<Card> looked;
        for (int i = 0; i < 3; ++i) { looked.push_back(a.players[0].library.DrawTop()); }
        TopDisposition keep;
        keep.top_order = { 0, 1, 2 };
        ApplyTopDisposition(a, looked, keep, LookKind::Reorder);
    }
    REQUIRE(a.players[0].library.KnownTopRun() == 3);
    ShuffleAfterSearch(a, 0);
    CHECK(a.players[0].library.KnownTopMask() == 0u);
    GameState fresh = StateNc({}, 0x77ull);
    nclib::BlindCopy(a, 23);
    nclib::BlindCopy(fresh, 23);
    CHECK(NumbersNc(a.players[0].library) == NumbersNc(fresh.players[0].library));

    // A scry 2 bottoming both cards, in a chosen order: they are KNOWN on the bottom, in that order.
    GameState s = StateNc({}, 0);
    {
        std::vector<Card> looked;
        for (int i = 0; i < 2; ++i) { looked.push_back(s.players[0].library.DrawTop()); }
        TopDisposition bottom_both;   // nothing kept on top
        ApplyTopDisposition(s, looked, bottom_both, LookKind::Scry);
    }
    REQUIRE(s.players[0].library.KnownBottom() == 2);
    nclib::BlindCopy(s, 31);
    const Library& lib = s.players[0].library;
    CHECK(lib.RawAt(lib.size() - 2).m_number == 1000);
    CHECK(lib.RawAt(lib.size() - 1).m_number == 1001);
}

// The sampled copy's shuffle (docs/design/duel-nc.md 6.7): inside a re-keyed copy under the blind search, a shuffle keeps
// the unseen cards in their sampled order (one imagined future for every line, whenever it shuffles) and sends only the
// KNOWN cards (a Ponder keep) to random positions. The real state (small salts) and the search outside blind mode keep
// the full keyed reshuffle (the controls: the test has power).
TEST_CASE("duel NC: a shuffle inside the sampled copy keeps the unseen order and disperses only known cards")
{
    auto ponder_keep = [](GameState& g)
    {
        std::vector<Card> looked;
        for (int i = 0; i < 3; ++i) { looked.push_back(g.players[0].library.DrawTop()); }
        TopDisposition keep;
        keep.top_order = { 0, 1, 2 };
        ApplyTopDisposition(g, looked, keep, LookKind::Reorder);
    };
    BlindOnNc _blind;
    GameState a = StateNc({}, 0);
    nclib::BlindCopy(a, 4242);
    const std::vector<int> sampled = NumbersNc(a.players[0].library);
    // Nothing known: a fetch's shuffle in the copy moves no card (and still bumps the ordinal).
    {
        GameState c = a;
        const auto sc0 = c.search_count;
        ShuffleEvalGuard _se(true);
        ShuffleAfterSearch(c, 0);
        CHECK(NumbersNc(c.players[0].library) == sampled);
        CHECK(c.search_count == sc0 + 1);
    }
    // A Ponder keep, then a shuffle: the 21 unseen cards keep their relative order, the 3 known ones are dispersed (not
    // all still on top), and nothing is known afterwards.
    {
        GameState c = a;
        ponder_keep(c);
        REQUIRE(c.players[0].library.KnownTopRun() == 3);
        const std::vector<int> top3(sampled.begin(), sampled.begin() + 3);
        ShuffleEvalGuard _se(true);
        ShuffleAfterSearch(c, 0);
        const std::vector<int> after = NumbersNc(c.players[0].library);
        CHECK(after.size() == sampled.size());
        std::vector<int> unseen_after;
        for (int n : after) { if (std::find(top3.begin(), top3.end(), n) == top3.end()) { unseen_after.push_back(n); } }
        CHECK(unseen_after == std::vector<int>(sampled.begin() + 3, sampled.end()));
        CHECK(std::vector<int>(after.begin(), after.begin() + 3) != top3);
        CHECK(c.players[0].library.KnownTopMask() == 0u);
    }
    // Controls: the real state (salts not re-keyed), and the copy outside the blind mode, reshuffle in full.
    {
        GameState r = StateNc({}, 0);
        const std::vector<int> before = NumbersNc(r.players[0].library);
        ShuffleEvalGuard _se(true);
        ShuffleAfterSearch(r, 0);
        CHECK(NumbersNc(r.players[0].library) != before);
    }
    {
        GameState c = a;
        gamesetup::t_setup.blind_salt = -1;
        ShuffleEvalGuard _se(true);
        ShuffleAfterSearch(c, 0);
        gamesetup::t_setup.blind_salt = 1;
        CHECK(NumbersNc(c.players[0].library) != sampled);
    }
}

TEST_CASE("duel NC: the turn search's decision is invariant to the order of the unseen library")
{
    EnsureCardsNc();
    BlindOnNc blind;
    REQUIRE(gamesetup::BlindSearchSalt() >= 0);
    // No draw happens in the main phase (lands and creatures only), so the whole result is the decision.
    auto play = [](std::uint64_t perm)
    {
        GameState s = StateNc({ "Forest", "Llanowar Elves", "Elvish Mystic", "Lightning Bolt", "Mountain" }, perm);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 10);
        eng.TakeTurn(s, /*is_pre_combat=*/true, ResolveAllNc);
        std::vector<std::string> hand;
        for (const Card& c : s.players[0].hand) { hand.push_back(c.m_name.str()); }
        std::sort(hand.begin(), hand.end());
        return std::make_pair(BoardNamesNc(s), hand);
    };
    const auto base = play(0);
    CHECK(!base.first.empty());   // it did something (a land at least)
    for (std::uint64_t perm : { 0x1ull, 0x22ull, 0x333ull, 0x4444ull })
    {
        const auto other = play(perm);
        CHECK(other.first == base.first);
        CHECK(other.second == base.second);
    }
}

TEST_CASE("duel NC: a scry is decided at the reveal, invariant to the unseen order below it")
{
    EnsureCardsNc();
    BlindOnNc blind;
    auto pick = [](std::uint64_t perm)
    {
        GameState s = StateNc({ "Forest", "Elvish Mystic" }, perm, /*from=*/1);   // the scried card is the same
        AIEngine eng(MulliganProfile::DefaultProfile(), 2, 10);
        std::vector<Card> looked{ s.players[0].library.RawAt(0) };
        const std::vector<TopDisposition> cands = TopDispositionCandidates(s, looked, LookKind::Scry);
        REQUIRE(cands.size() >= 2);
        return eng.BlindChooseOutcome(s, static_cast<int>(cands.size()), [&](int i, GameState& c)
        {
            std::vector<Card> lk{ c.players[0].library.DrawTop() };
            ApplyTopDisposition(c, lk, cands[static_cast<std::size_t>(i)], LookKind::Scry);
        }, {}, "unit scry", 1);
    };
    const int base = pick(0);
    CHECK(base >= 0);
    for (std::uint64_t perm : { 0x9ull, 0x99ull, 0x999ull }) { CHECK(pick(perm) == base); }
}

TEST_CASE("duel NC: Ponder's order is chosen against the look, invariant to the unseen order below it")
{
    EnsureCardsNc();
    BlindOnNc blind;
    const CardDefinition* pd = CardDatabase::Instance().Lookup("Ponder");
    REQUIRE(pd != nullptr);
    auto pick = [&](std::uint64_t perm)
    {
        GameState s = StateNc({ "Forest", "Elvish Mystic", "Island" }, perm, /*from=*/3);   // the look is the same
        AIEngine eng(MulliganProfile::DefaultProfile(), 2, 10);
        StackEntry e;
        e.source = CardNc("Ponder", 500);
        e.controller_index = 0;
        return eng.BlindChooseDrawSpell(s, e, *pd, /*is_pre_combat=*/true);
    };
    const int base = pick(0);
    for (std::uint64_t perm : { 0x5ull, 0x55ull, 0x555ull }) { CHECK(pick(perm) == base); }
}

TEST_CASE("duel NC: a non-clairvoyant duel plays to a result, deterministically")
{
    EnsureCardsNc();
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    const Decklist db = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Goblins/Goblins.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    auto run = [&](bool nc)
    {
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = 100; c.a.nc = nc;
        c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 201; c.b.nc = nc;
        c.game_index = 0;
        c.max_turns = 15;
        c.job = "unit-nc";
        return duel::RunDuel(c);
    };
    const duel::DuelResult r1 = run(true);
    const duel::DuelResult r2 = run(true);
    CHECK(r1.winner == r2.winner);
    CHECK(r1.round == r2.round);
    CHECK(r1.a_digest == r2.a_digest);
    CHECK(r1.b_digest == r2.b_digest);
    CHECK(r1.winner != 0);
    // The side thread's blind mode is scoped to the duel: this thread is untouched.
    CHECK(gamesetup::BlindSearchSalt() < 0);
}
