// spd-remand (docs/design/duel-spd-remand.md): Unpredictable Cyclone's SELF-REMAND prune, MTG_DUEL_CYC_SELF_REMAND
// (heurarm DUEL_CYC_SELF_REMAND, DEFAULT OFF). USER 2027-01-02: "I would probably prune unnecessary uses of remand on
// your own cards ... The top one would be remanding cyclers when they are cast by Cyclone."
//   * a self-Remand of a non-cycler own spell is refused (the hand-cast rider, Remand on Remand, a non-cycler walk hit);
//   * exception (a): the take-and-Remand of a Cyclone walk hit that is a draw cycler (not a surplus Cyclone) stays;
//   * exceptions (b) recast-by-mana and (c) fizzle-the-rider (in response to an opposing counter) -- their predicates;
//   * a Remand on an OPPONENT's spell is untouched; the take / decline answers are untouched; flag off = the goldfish
//     answers exactly.
// Also spd-prunecyc P2's confounder C3 (USER 2027-01-02): a Confusion in the Ranks-type watcher reopens the decline.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/CycloneDuel.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/SpdPrunes.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace duel
{
bool DuelLeafHeldCounterForTest(GameState& xs, const GameState& y_st, const duelresp::Responder* y_menu,
                                const StackEntry& e, GameState* y_after);   // DuelRunner.cpp
}

namespace
{
const CardDefinition& SrDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card SrCard(const std::string& name, int number)
{
    Card c = SrDef(name).card;
    c.m_number = number;
    return c;
}
void SrPut(GameState& s, const std::string& name, int number, int controller, bool tapped = false)
{
    Permanent p;
    p.card = SrCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}
const Decklist& SrDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    SrDef("Island");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const char* const kSrCyc = "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod";
const char* const kSrEE  = "decks/Enchanted Evening/Enchanted Evening.cod";
const CycloneDuel& SrCycVsEE()
{
    const Decklist& ee = SrDeck(kSrEE);
    const DecisionProvider& p = duelprov::SelectDuelProvider(DetectDecisionProvider(SrDeck(kSrCyc)), ee,
                                                             DetectDecisionProvider(ee), nullptr);
    const CycloneDuel* c = dynamic_cast<const CycloneDuel*>(&p);
    REQUIRE(c != nullptr);
    return *c;
}
struct SrArm
{
    heurarm::Arm saved;
    SrArm(heurarm::Slot slot, int v) : saved(heurarm::t_arm) { heurarm::t_arm[static_cast<int>(slot)] = static_cast<std::int8_t>(v); }
    ~SrArm() { heurarm::t_arm = saved; }
};
// Cyclone's main phase: our Unpredictable Cyclone (#30) and five untapped Islands; the opponent holds two Forests.
GameState SrBoard(bool cyclone_out = true)
{
    SrDef("Island");
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 11;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    s.players[0].life = 20;
    s.players[1].life = 20;
    if (cyclone_out) { SrPut(s, "Unpredictable Cyclone", 30, 0); }
    for (int k = 0; k < 5; ++k) { SrPut(s, "Island", 40 + k, 0); }
    SrPut(s, "Forest", 60, 1);
    SrPut(s, "Forest", 61, 1);
    return s;
}
const std::vector<std::string>& SrPool()
{
    static const std::vector<std::string> v = { "Ponder", "Brainstorm", "Remand", "Street Wraith", "Curator of Mysteries",
                                                "Unpredictable Cyclone", "Emrakul, the Aeons Torn",
                                                "Ulamog, the Ceaseless Hunger", "Ulamog, the Infinite Gyre", "Toxic Deluge" };
    return v;
}
}  // namespace

TEST_CASE("spd-remand: the lever defaults OFF")
{
    heurarm::Clear();
    CHECK_FALSE(CycloneDuel::SelfRemandOn());
}

TEST_CASE("spd-remand: a draw cycler is read off card data")
{
    CHECK(CycloneDuel::DrawCycler(SrDef("Street Wraith")));          // cycling -- pay 2 life
    CHECK(CycloneDuel::DrawCycler(SrDef("Curator of Mysteries")));   // cycling {U}
    CHECK(CycloneDuel::DrawCycler(SrDef("Unpredictable Cyclone")));  // cycling {2}
    CHECK_FALSE(CycloneDuel::DrawCycler(SrDef("Ponder")));
    CHECK_FALSE(CycloneDuel::DrawCycler(SrDef("Remand")));
    CHECK_FALSE(CycloneDuel::DrawCycler(SrDef("Emrakul, the Aeons Torn")));
}

TEST_CASE("spd-remand: exception (a) -- a Cyclone-cast draw cycler keeps its Remand, a surplus Cyclone does not")
{
    const GameState s = SrBoard(true);
    CHECK(spdprune::SelfRemandKeepFreeCast(CycloneDuel::SelfRemandHitOf(s, 0, SrDef("Street Wraith"))));
    CHECK(spdprune::SelfRemandKeepFreeCast(CycloneDuel::SelfRemandHitOf(s, 0, SrDef("Curator of Mysteries"))));
    CHECK_FALSE(spdprune::SelfRemandKeepFreeCast(CycloneDuel::SelfRemandHitOf(s, 0, SrDef("Unpredictable Cyclone"))));
    CHECK_FALSE(spdprune::SelfRemandKeepFreeCast(CycloneDuel::SelfRemandHitOf(s, 0, SrDef("Emrakul, the Aeons Torn"))));
}

TEST_CASE("spd-remand: lever ON -- own non-cycler spells lose the Remand, a Cyclone-cast cycler keeps it")
{
    heurarm::Clear();
    const CycloneDuel& cd = SrCycVsEE();
    const GameState s = SrBoard(true);
    SrArm on(heurarm::DUEL_CYC_SELF_REMAND, 1);
    // The hand-cast rider: Ponder / Brainstorm (the goldfish ceiling admits MV 1) are refused.
    REQUIRE(cd.CycloneProvider::AdmitRemandRider(s, 0, SrDef("Ponder")));
    CHECK_FALSE(cd.AdmitRemandRider(s, 0, SrDef("Ponder")));
    CHECK_FALSE(cd.AdmitRemandRider(s, 0, SrDef("Brainstorm")));
    // The take-and-Remand of a walk hit.
    CHECK(cd.AdmitRemandOnFreeCast(s, 0, SrDef("Street Wraith")));          // exception (a)
    CHECK(cd.AdmitRemandOnFreeCast(s, 0, SrDef("Curator of Mysteries")));   // exception (a)
    REQUIRE(cd.CycloneProvider::AdmitRemandOnFreeCast(s, 0, SrDef("Emrakul, the Aeons Torn")));
    CHECK_FALSE(cd.AdmitRemandOnFreeCast(s, 0, SrDef("Emrakul, the Aeons Torn")));   // a 2-mana cantrip on ourselves
    REQUIRE(cd.CycloneProvider::AdmitRemandOnFreeCast(s, 0, SrDef("Unpredictable Cyclone")));
    CHECK_FALSE(cd.AdmitRemandOnFreeCast(s, 0, SrDef("Unpredictable Cyclone")));     // surplus: folds the old prune
    // Remand on our own Remand, and the Remand-only cast (both ride the rider hook), never offered.
    CHECK_FALSE(cd.AdmitRemandOnRemand(s, 0, SrDef("Remand")));
    CHECK_FALSE(cd.AdmitRemandOnlyCast(s, 0, SrDef("Toxic Deluge")));
}

TEST_CASE("spd-remand: lever OFF -- every answer is the goldfish provider's, exactly")
{
    heurarm::Clear();
    const CycloneDuel& cd = SrCycVsEE();
    for (bool out : { true, false })
    {
        const GameState s = SrBoard(out);
        SrArm off(heurarm::DUEL_CYC_SELF_REMAND, 0);
        for (const std::string& n : SrPool())
        {
            INFO(n << " cyclone_out=" << out);
            const CardDefinition& d = SrDef(n);
            CHECK(cd.AdmitRemandRider(s, 0, d) == cd.CycloneProvider::AdmitRemandRider(s, 0, d));
            CHECK(cd.AdmitRemandOnRemand(s, 0, d) == cd.CycloneProvider::AdmitRemandOnRemand(s, 0, d));
            CHECK(cd.AdmitRemandOnlyCast(s, 0, d) == cd.CycloneProvider::AdmitRemandOnlyCast(s, 0, d));
            // The surplus prune (its own lever, OFF) is the only other difference the duel class may make here.
            CHECK(cd.AdmitRemandOnFreeCast(s, 0, d) == cd.CycloneProvider::AdmitRemandOnFreeCast(s, 0, d));
        }
    }
}

TEST_CASE("spd-remand: the take / decline answers (the 'do nothing more' side of the walk) are untouched")
{
    heurarm::Clear();
    const CycloneDuel& cd = SrCycVsEE();
    const GameState s = SrBoard(true);
    for (const std::string& n : SrPool())
    {
        INFO(n);
        const CardDefinition& d = SrDef(n);
        bool dom_off = false, take_off = false;
        {
            SrArm off(heurarm::DUEL_CYC_SELF_REMAND, 0);
            dom_off = cd.FreeCastTakeDominated(s, 0, d);
            take_off = cd.TakeFreeCast(s, 0, d);
        }
        SrArm on(heurarm::DUEL_CYC_SELF_REMAND, 1);
        CHECK(cd.FreeCastTakeDominated(s, 0, d) == dom_off);
        CHECK(cd.TakeFreeCast(s, 0, d) == take_off);
    }
}

TEST_CASE("spd-remand: a Remand on the OPPONENT's spell is untouched (the leaf's held counter)")
{
    heurarm::Clear();
    const CycloneDuel& cd = SrCycVsEE();
    const duelresp::Responder* resp = dynamic_cast<const duelresp::Responder*>(&cd);
    REQUIRE(resp != nullptr);
    SrArm on(heurarm::DUEL_CYC_SELF_REMAND, 1);
    // EE (active, player 0 of X) casts Opalescence; Cyclone (player 1) holds Remand and two untapped Islands.
    GameState xs;
    xs.active_player_index = 0;
    xs.turn_number = 4;
    xs.phase = Phase::PreCombatMain;
    xs.step = Step::MainPhase;
    xs.players[0].life = gamesetup::StartingLife();
    xs.players[1].life = 20;
    for (int k = 0; k < 4; ++k) { SrPut(xs, "Plains", 10 + k, 0); }
    for (int k = 0; k < 2; ++k) { SrPut(xs, "Island", GameState::kDuelProjectionBase + 300 + k, 1); }
    for (int k = 0; k < 6; ++k) { xs.players[0].library.push_back(SrCard("Plains", 900 + k)); }
    for (int k = 0; k < 6; ++k) { xs.players[1].library.push_back(SrCard("Island", 100900 + k)); }
    GameState own;
    own.active_player_index = 0;
    own.turn_number = 4;
    own.phase = Phase::PreCombatMain;
    own.step = Step::MainPhase;
    own.players[0].life = own.players[1].life = gamesetup::StartingLife();
    for (int k = 0; k < 2; ++k) { SrPut(own, "Island", 300 + k, 0); }
    own.players[0].hand.push_back(SrCard("Remand", 500));
    for (int k = 0; k < 6; ++k) { own.players[0].library.push_back(SrCard("Island", 700 + k)); }
    for (int k = 0; k < 6; ++k) { own.players[1].library.push_back(SrCard("Plains", 800 + k)); }
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = SrCard("Opalescence", 50);
    e.controller_index = 0;
    GameState after;
    CHECK(duel::DuelLeafHeldCounterForTest(xs, own, resp, e, &after));
    bool back = false;
    for (const Card& c : xs.players[0].hand) { if (c.m_number == 50) { back = true; } }
    CHECK(back);
}

TEST_CASE("spd-remand: exception (b) -- the counter can be HARD-cast again from untapped mana (mana only)")
{
    GameState v;   // the counter's controller is player 1 here
    SrPut(v, "Island", 70, 1);
    SrPut(v, "Island", 71, 1);
    SrPut(v, "Island", 72, 1, /*tapped=*/true);
    const ModalPlan none;
    // Counterspell {U}{U} with two untapped Islands: they would recast it -> Remand our own spell stays offered.
    spdprune::CounterFacts f = CycloneDuel::CounterFactsOf(v, 1, SrDef("Counterspell"), none, true);
    CHECK(f.opp_spare_mana == 2);
    CHECK(spdprune::SelfRemandReopenRecast(f));
    CHECK(spdprune::SelfRemandReopenVsCounter(f));
    // One Island: no recast.
    GameState one;
    SrPut(one, "Island", 70, 1);
    CHECK_FALSE(spdprune::SelfRemandReopenRecast(CycloneDuel::CounterFactsOf(one, 1, SrDef("Counterspell"), none, true)));
    // Force of Will {3}{U}{U}: its pitch recast does NOT count (USER: "having mana to recast it is more what I was
    // thinking of"), so two Islands do not open (b); it has no rider either, so (c) is shut too.
    const spdprune::CounterFacts fow = CycloneDuel::CounterFactsOf(v, 1, SrDef("Force of Will"), none, true);
    CHECK_FALSE(spdprune::SelfRemandReopenRecast(fow));
    CHECK_FALSE(spdprune::SelfRemandReopenVsCounter(fow));
    // Not aimed at our spell: nothing opens.
    CHECK_FALSE(spdprune::SelfRemandReopenVsCounter(CycloneDuel::CounterFactsOf(v, 1, SrDef("Counterspell"), none, false)));
}

TEST_CASE("spd-remand: exception (c) -- the counter's rider fizzles with our spell (Dismiss, Cryptic counter + draw)")
{
    GameState tapped_out;   // no untapped mana: (b) is shut, so (c) alone decides
    SrPut(tapped_out, "Island", 70, 1, /*tapped=*/true);
    const ModalPlan none;
    const spdprune::CounterFacts dismiss = CycloneDuel::CounterFactsOf(tapped_out, 1, SrDef("Dismiss"), none, true);
    CHECK(dismiss.extras);
    CHECK(dismiss.only_target_ours);
    CHECK(spdprune::SelfRemandReopenFizzle(dismiss));
    CHECK(spdprune::SelfRemandReopenVsCounter(dismiss));
    // Counterspell: no rider -> nothing is lost by the counter -> (c) shut.
    CHECK_FALSE(spdprune::SelfRemandReopenFizzle(CycloneDuel::CounterFactsOf(tapped_out, 1, SrDef("Counterspell"), none, true)));
    // Cryptic Command's printed modes: CounterSpell, BouncePermanent, TapAllOppCreatures, YouDraw.
    const CardDefinition& cryptic = SrDef("Cryptic Command");
    REQUIRE(cryptic.params.modal_modes.size() == 4);
    REQUIRE(cryptic.params.modal_modes[0] == ModalMode::CounterSpell);
    REQUIRE(cryptic.params.modal_modes[1] == ModalMode::BouncePermanent);
    REQUIRE(cryptic.params.modal_modes[3] == ModalMode::YouDraw);
    ModalPlan counter_draw;
    counter_draw.mask = static_cast<std::uint8_t>((1u << 0) | (1u << 3));
    const spdprune::CounterFacts cd = CycloneDuel::CounterFactsOf(tapped_out, 1, cryptic, counter_draw, true);
    CHECK(spdprune::SelfRemandReopenFizzle(cd));   // its only target leaves: the whole spell does not resolve (608.2b)
    ModalPlan counter_bounce;
    counter_bounce.mask = static_cast<std::uint8_t>((1u << 0) | (1u << 1));
    counter_bounce.tgt[1] = 60;
    const spdprune::CounterFacts cb = CycloneDuel::CounterFactsOf(tapped_out, 1, cryptic, counter_bounce, true);
    CHECK(cb.extras);
    CHECK_FALSE(cb.only_target_ours);                // the bounce keeps a legal target and still resolves
    CHECK_FALSE(spdprune::SelfRemandReopenFizzle(cb));
    CHECK_FALSE(spdprune::SelfRemandReopenVsCounter(cb));
}

TEST_CASE("spd-prunecyc P2 C3: a control-exchange watcher on either side keeps the decline")
{
    GameState s = SrBoard(true);
    CHECK_FALSE(spdprune::TakeReopen(CycloneDuel::TakeFactsOf(s, 0, SrDef("Street Wraith"))));
    GameState theirs = s;
    SrPut(theirs, "Confusion in the Ranks", 80, 1);
    CHECK(spdprune::TakeReopen(CycloneDuel::TakeFactsOf(theirs, 0, SrDef("Street Wraith"))));
    GameState ours = s;
    SrPut(ours, "Confusion in the Ranks", 80, 0);
    CHECK(spdprune::TakeReopen(CycloneDuel::TakeFactsOf(ours, 0, SrDef("Emrakul, the Aeons Torn"))));
}
