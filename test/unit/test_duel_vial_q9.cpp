// Q9 (USER 2026-12-22): Aether Vial at instant speed in 1v1 duels (docs/design/duel-vial-instant-speed.md).
//   (a) our own combat: a lord Vial put after blockers (opresp::ActiveWindows / ActivePuts);
//   (c) our main phase: a lord put before Phantasmal Image so Image copies it, or the two swapped (TurnSolver plans);
//   (d) Vodalian Hexcatcher Vialed in to counter an opponent's noncreature spell (responder menu and active answers);
//   (e) Cosi's Trickster: the opponent-shuffle trigger (ShuffleAfterSearch), the Vial put after a library-searching spell,
//       and the end-of-turn crack response's put helpers (ShuffleWatcherPuts / VialPut).
// "Pass" is never listed by a menu: the driver always offers it, and it wins ties.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameSetup.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

void LoadQ9()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState FreshQ9()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card RealQ9(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int FindQ9(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
Permanent& OursQ9(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false, int charge = 0)
{
    Permanent p;
    p.card = RealQ9(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.tapped = tapped;
    p.charge_counters = charge;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
    return own.battlefield.back();
}

// A permanent of player 0 of `s` (the active side's own state).
Permanent& MineQ9(GameState& s, const std::string& name, int number, bool tapped = false, int charge = 0)
{
    Permanent p;
    p.card = RealQ9(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.tapped = tapped;
    p.charge_counters = charge;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

StackEntry SpellQ9(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = RealQ9(name, number);
    e.controller_index = 0;
    return e;
}

std::vector<Option> MenuQ9(const GameState& X, const GameState& own, Window w, const StackEntry* spell = nullptr)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.spell = spell;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* LabelledQ9(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}

int CountLabelledQ9(const std::vector<Option>& m, const std::string& prefix)
{
    int n = 0;
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { ++n; } }
    return n;
}

template <typename Zone>
bool InZoneQ9(const Zone& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }

int PlusOn(const GameState& s, int number)
{
    const int i = FindQ9(s, number);
    return i < 0 ? -1 : PlusCountersOn(s.battlefield[static_cast<std::size_t>(i)]);
}
}  // namespace

TEST_CASE("Duel Q9 (d): Aether Vial -> Vodalian Hexcatcher, then sacrifice a Merfolk to counter a noncreature spell")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    OursQ9(own, X, "Lord of Atlantis", 21);
    own.players[0].hand.push_back(RealQ9("Vodalian Hexcatcher", 12));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    const StackEntry opal = SpellQ9("Opalescence", 50);
    const std::vector<Option> m = MenuQ9(X, own, Window::AfterCast, &opal);
    // The new Hexcatcher itself, or the Lord. No Islands: the flash route is not payable; the Vial route needs no mana.
    CHECK(CountLabelledQ9(m, "Aether Vial -> Vodalian Hexcatcher") == 2);
    CHECK(CountLabelledQ9(m, "Vodalian Hexcatcher (flash") == 0);
    const Option* lord = LabelledQ9(m, "Aether Vial -> Vodalian Hexcatcher (sacrificing Lord");
    REQUIRE(lord != nullptr);
    CHECK(lord->tax == 1);
    CHECK(lord->counter == Option::Counter::Graveyard);
    GameState o2 = own;
    lord->pay(o2);
    REQUIRE(FindQ9(o2, 20) >= 0);
    CHECK(o2.battlefield[static_cast<std::size_t>(FindQ9(o2, 20))].tapped);   // the Vial paid
    CHECK(FindQ9(o2, 12) >= 0);                                                // the Hexcatcher put
    CHECK(FindQ9(o2, 21) < 0);                                                 // the Lord sacrificed
    CHECK_FALSE(InZoneQ9(o2.players[0].hand, 12));
    GameState x2 = X;
    lord->pay_active(x2);
    CHECK(FindQ9(x2, kProjBase + 21) < 0);
    CHECK(FindQ9(x2, kProjBase + 12) >= 0);
    REQUIRE(FindQ9(x2, kProjBase + 20) >= 0);
    CHECK(x2.battlefield[static_cast<std::size_t>(FindQ9(x2, kProjBase + 20))].tapped);
    // A creature spell: no counter. A Vial at the wrong charge: no Vial route.
    const StackEntry elf = SpellQ9("Llanowar Elves", 52);
    CHECK(CountLabelledQ9(MenuQ9(X, own, Window::AfterCast, &elf), "Aether Vial -> Vodalian Hexcatcher") == 0);
    GameState own1 = FreshQ9(), X1 = FreshQ9();
    OursQ9(own1, X1, "Aether Vial", 20, false, /*charge=*/1);
    own1.players[0].hand.push_back(RealQ9("Vodalian Hexcatcher", 12));
    CHECK(CountLabelledQ9(MenuQ9(X1, own1, Window::AfterCast, &opal), "Aether Vial -> Vodalian Hexcatcher") == 0);
    // A tapped Vial: none.
    GameState own2 = FreshQ9(), X2 = FreshQ9();
    OursQ9(own2, X2, "Aether Vial", 20, /*tapped=*/true, /*charge=*/2);
    own2.players[0].hand.push_back(RealQ9("Vodalian Hexcatcher", 12));
    CHECK(CountLabelledQ9(MenuQ9(X2, own2, Window::AfterCast, &opal), "Aether Vial -> Vodalian Hexcatcher") == 0);
}

TEST_CASE("Duel Q9 (d): the active side answers the responder's noncreature spell with Vial -> Hexcatcher, sacrificing")
{
    LoadQ9();
    GameState X = FreshQ9();
    MineQ9(X, "Aether Vial", 5, false, /*charge=*/2);
    MineQ9(X, "Lord of Atlantis", 6);
    X.players[0].hand.push_back(RealQ9("Vodalian Hexcatcher", 7));
    const CardDefinition* fov = CardDatabase::Instance().Lookup("Force of Vigor");
    REQUIRE(fov != nullptr);
    Option f;
    f.label = "Force of Vigor";
    f.spell_def = fov;
    f.spell_number = 77;
    duelresp::CounterCtx cc;
    cc.window = Window::AfterAttackers;
    cc.active = &X;
    cc.answering = &f;
    cc.payer_can_pay = [](int) { return false; };
    std::vector<Option> a;
    opresp::Answers(cc, a);
    CHECK(CountLabelledQ9(a, "Aether Vial -> Vodalian Hexcatcher") == 2);   // itself, or the Lord
    const Option* self = LabelledQ9(a, "Aether Vial -> Vodalian Hexcatcher (sacrificing itself");
    REQUIRE(self != nullptr);
    CHECK(self->counters_answered);
    GameState x2 = X;
    self->pay_active(x2);
    CHECK(x2.battlefield[static_cast<std::size_t>(FindQ9(x2, 5))].tapped);
    CHECK(FindQ9(x2, 7) < 0);
    CHECK(InZoneQ9(x2.players[0].graveyard, 7));
    CHECK(FindQ9(x2, 6) >= 0);
    // The responder can pay {1}: no tax counter is offered.
    a.clear();
    cc.payer_can_pay = [](int) { return true; };
    opresp::Answers(cc, a);
    CHECK(CountLabelledQ9(a, "Aether Vial -> Vodalian Hexcatcher") == 0);
}

TEST_CASE("Duel Q9 (e): Cosi's Trickster gets a +1/+1 counter when an OPPONENT shuffles, not when its controller does")
{
    LoadQ9();
    GameState s = FreshQ9();
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(RealQ9("Island", 900 + k)); }
    for (int k = 0; k < 6; ++k) { s.players[1].library.push_back(RealQ9("Forest", 950 + k)); }
    Permanent t;
    t.card = RealQ9("Cosi's Trickster", 30);
    t.controller_index = 1;
    t.owner_index = 1;
    s.battlefield.push_back(t);
    Permanent m;
    m.card = RealQ9("Cosi's Trickster", 31);
    m.controller_index = 0;
    m.owner_index = 0;
    s.battlefield.push_back(m);
    ShuffleAfterSearch(s, 0);   // player 0 shuffles: player 1's Trickster triggers
    CHECK(PlusOn(s, 30) == 1);
    CHECK(PlusOn(s, 31) == 0);
    ShuffleAfterSearch(s, 0);
    CHECK(PlusOn(s, 30) == 2);
    ShuffleAfterSearch(s, 1);   // player 1 shuffles: player 0's Trickster triggers
    CHECK(PlusOn(s, 31) == 1);
    CHECK(PlusOn(s, 30) == 2);
}

TEST_CASE("Duel Q9 (e): after a library-searching spell, a Vial put of Cosi's Trickster is offered (and nothing else "
          "without a threat to the Vial)")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/1);
    own.players[0].hand.push_back(RealQ9("Cosi's Trickster", 12));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    const StackEntry tutor = SpellQ9("Idyllic Tutor", 50);
    const std::vector<Option> m = MenuQ9(X, own, Window::AfterCast, &tutor);
    const Option* put = LabelledQ9(m, "Aether Vial -> Cosi's Trickster");
    REQUIRE(put != nullptr);
    GameState x2 = X;
    put->pay_active(x2);
    if (put->resolve) { put->resolve(x2); }
    CHECK(FindQ9(x2, kProjBase + 12) >= 0);   // the projection the spell's shuffle will trigger
    // A spell that does not search: no put after the cast (the end step still offers it).
    const StackEntry opal = SpellQ9("Opalescence", 51);
    CHECK(LabelledQ9(MenuQ9(X, own, Window::AfterCast, &opal), "Aether Vial -> Cosi's Trickster") == nullptr);
    CHECK(LabelledQ9(MenuQ9(X, own, Window::EndStep), "Aether Vial -> Cosi's Trickster") != nullptr);
    // A searching spell admits only the shuffle watcher, not another creature at the Vial's charge.
    GameState own2 = FreshQ9(), X2 = FreshQ9();
    OursQ9(own2, X2, "Aether Vial", 20, false, /*charge=*/2);
    own2.players[0].hand.push_back(RealQ9("Lord of Atlantis", 13));
    CHECK(LabelledQ9(MenuQ9(X2, own2, Window::AfterCast, &tutor), "Aether Vial -> Lord of Atlantis") == nullptr);
}

TEST_CASE("Duel Q9 (e): the end-of-turn crack response's puts -- one per Vial level and watcher name; VialPut")
{
    LoadQ9();
    GameState own = FreshQ9();
    MineQ9(own, "Aether Vial", 20, false, /*charge=*/1);
    MineQ9(own, "Aether Vial", 21, false, /*charge=*/1);   // same level: one put
    own.players[0].hand.push_back(RealQ9("Cosi's Trickster", 12));
    own.players[0].hand.push_back(RealQ9("Lord of Atlantis", 13));
    const std::vector<opresp::WatcherPut> w = opresp::ShuffleWatcherPuts(own);
    REQUIRE(w.size() == 1);
    CHECK(w[0].card == 12);
    GameState g = own;
    CHECK(opresp::VialPut(g, w[0].vial, w[0].card));
    CHECK(FindQ9(g, 12) >= 0);
    CHECK(g.battlefield[static_cast<std::size_t>(FindQ9(g, w[0].vial))].tapped);
    CHECK_FALSE(opresp::VialPut(g, w[0].vial, w[0].card));   // tapped, and the card is gone
    FireOpponentShuffleWatchers(g, /*shuffler=*/1);
    CHECK(PlusOn(g, 12) == 1);
    // No watcher at the Vial's charge: nothing.
    GameState own2 = FreshQ9();
    MineQ9(own2, "Aether Vial", 20, false, /*charge=*/2);
    own2.players[0].hand.push_back(RealQ9("Cosi's Trickster", 12));
    CHECK(opresp::ShuffleWatcherPuts(own2).empty());
}

TEST_CASE("Duel Q9 (a): our own combat -- a lord Vial put after blockers (lords only, attackers required)")
{
    LoadQ9();
    GameState X = FreshQ9();
    MineQ9(X, "Aether Vial", 5, false, /*charge=*/2);
    MineQ9(X, "Silvergill Adept", 6);
    X.players[0].hand.push_back(RealQ9("Lord of Atlantis", 7));
    X.players[0].hand.push_back(RealQ9("Silvergill Adept", 8));   // mana value 2, not a lord: not offered
    CHECK((opresp::ActiveWindows(X) & WindowBit(Window::AfterBlockers)) != 0u);
    std::vector<int> atk{ FindQ9(X, 6) };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.declared_n = 1;
    std::vector<Option> out;
    opresp::ActivePuts(X, site, out);
    REQUIRE(out.size() == 1);
    CHECK(out[0].label == "Aether Vial -> Lord of Atlantis");
    GameState x2 = X;
    out[0].pay_active(x2);
    CHECK(FindQ9(x2, 7) >= 0);
    CHECK(x2.battlefield[static_cast<std::size_t>(FindQ9(x2, 5))].tapped);
    // No attackers, or another window: nothing.
    out.clear();
    std::vector<int> none;
    site.atk_idx = &none;
    opresp::ActivePuts(X, site, out);
    CHECK(out.empty());
    site.atk_idx = &atk;
    site.window = Window::AfterAttackers;
    opresp::ActivePuts(X, site, out);
    CHECK(out.empty());
    // The pre-turn mask over-approximates the upkeep charge: a Vial at 1 with a 2-drop lord still names the window.
    GameState X1 = FreshQ9();
    MineQ9(X1, "Aether Vial", 5, false, /*charge=*/1);
    X1.players[0].hand.push_back(RealQ9("Lord of Atlantis", 7));
    CHECK((opresp::ActiveWindows(X1) & WindowBit(Window::AfterBlockers)) != 0u);
    // A tapped Vial, or no lord in hand: no window.
    GameState X2 = FreshQ9();
    MineQ9(X2, "Aether Vial", 5, /*tapped=*/true, /*charge=*/2);
    X2.players[0].hand.push_back(RealQ9("Lord of Atlantis", 7));
    CHECK(opresp::ActiveWindows(X2) == 0u);
}

namespace
{
GameState MerfolkMainQ9()
{
    LoadQ9();
    static const MerfolkProvider prov;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.m_provider = &prov;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(RealQ9("Island", 900 + k)); }
    MineQ9(s, "Island", 300);
    MineQ9(s, "Island", 301);
    MineQ9(s, "Aether Vial", 302, false, /*charge=*/2);
    return s;
}

int LordsOn(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && p.card.m_name == "Lord of Atlantis") { ++n; } }
    return n;
}

// Some enumerated main-1 plan holding both actions realises two Lords (the Image a copy of the Lord).
bool SomePlanMakesTwoLords(const GameState& s, Action::Kind lord_kind, Action::Kind image_kind)
{
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
    for (const TurnSolver::Plan& p : plans)
    {
        bool lord = false, image = false;
        for (const Action& a : p.actions)
        {
            if (a.kind == lord_kind && a.card_name.str() == "Lord of Atlantis") { lord = true; }
            if (a.kind == image_kind && a.card_name.str() == "Phantasmal Image") { image = true; }
        }
        if (!lord || !image) { continue; }
        GameState after = s;
        TurnSolver::ApplyPlan(after, p, /*is_pre_combat=*/true);
        if (LordsOn(after) == 2) { return true; }
    }
    return false;
}
}  // namespace

// The Image's decline-copy and apply-time-copy casts must survive plan-signature dedup as
// separate variants. A Vialed lord resolves first at the rank order, then Image copies it.
TEST_CASE("Duel Q9 (c): our main phase -- a Vialed lord resolves before Phantasmal Image, so Image can copy it")
{
    GameState s = MerfolkMainQ9();
    s.players[0].hand.push_back(RealQ9("Lord of Atlantis", 10));
    s.players[0].hand.push_back(RealQ9("Phantasmal Image", 11));
    CHECK(SomePlanMakesTwoLords(s, Action::Kind::ActivateVial, Action::Kind::CastFromHand));
}

TEST_CASE("Duel Q9 (c): ...or the two swapped -- the lord cast, then Image Vialed in as a copy of it")
{
    GameState s = MerfolkMainQ9();
    s.players[0].hand.push_back(RealQ9("Phantasmal Image", 11));
    s.players[0].hand.push_back(RealQ9("Lord of Atlantis", 10));
    CHECK(SomePlanMakesTwoLords(s, Action::Kind::CastFromHand, Action::Kind::ActivateVial));
}

TEST_CASE("Duel Q9: off-turn Vialed Image searches both sides' copy sources")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    OursQ9(own, X, "Lord of Atlantis", 21);
    OursQ9(own, X, "Silvergill Adept", 22);
    // This creature entered during X's turn, after the owner-side snapshot. Its
    // public card is live in X even though it has no owner-side projection yet.
    MineQ9(X, "Llanowar Elves", 40);
    MineQ9(X, "Monastery Swiftspear", 42);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));
    own.players[0].library.push_back(RealQ9("Island", 100));

    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    CHECK(CountLabelledQ9(menu, "Aether Vial -> Phantasmal Image") == 5);
    const Option* lord = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Lord of Atlantis");
    const Option* elf = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Llanowar Elves");
    const Option* adept = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Silvergill Adept");
    const Option* swiftspear = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Monastery Swiftspear");
    const Option* decline = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (decline copy)");
    REQUIRE(lord != nullptr);
    REQUIRE(elf != nullptr);
    REQUIRE(adept != nullptr);
    REQUIRE(swiftspear != nullptr);
    REQUIRE(decline != nullptr);  // "may" copy: passing this choice is legal

    for (const auto& [option, expected] : std::vector<std::pair<const Option*, std::string>>{
             {lord, "Lord of Atlantis"}, {elf, "Llanowar Elves"},
             {adept, "Silvergill Adept"}, {swiftspear, "Monastery Swiftspear"}})
    {
        GameState owner_after = own, active_after = X;
        option->pay(owner_after);
        option->pay_active(active_after);
        option->resolve(active_after);
        const int oi = FindQ9(owner_after, 12), xi = FindQ9(active_after, kProjBase + 12);
        REQUIRE(oi >= 0);
        REQUIRE(xi >= 0);
        const Permanent& op = owner_after.battlefield[static_cast<std::size_t>(oi)];
        const Permanent& xp = active_after.battlefield[static_cast<std::size_t>(xi)];
        CHECK(op.card.m_name.str() == expected);
        // A non-cross-side creature is represented by its public "(opp)" projection in X.
        CHECK(xp.card.m_name.str() == expected + " (opp)");
        CHECK(op.copy_printed_name.str() == "Phantasmal Image");
        CHECK(xp.copy_printed_name.str() == "Phantasmal Image");
        CHECK(CardHasSubtype(op.card, "Illusion"));
        CHECK(CardHasSubtype(xp.card, "Illusion"));
        CHECK(owner_after.battlefield[static_cast<std::size_t>(FindQ9(owner_after, 20))].tapped);
        CHECK(active_after.battlefield[static_cast<std::size_t>(FindQ9(active_after, kProjBase + 20))].tapped);
        if (option == adept) { CHECK(InZoneQ9(owner_after.players[0].hand, 100)); }
    }
    GameState owner_declined = own, active_declined = X;
    decline->pay(owner_declined);
    decline->pay_active(active_declined);
    decline->resolve(active_declined);
    CHECK(FindQ9(owner_declined, 12) < 0);  // printed Image is 0/0 and dies to SBA
    CHECK(FindQ9(active_declined, kProjBase + 12) < 0);

    GameState Xgone = X;
    const int removed = FindQ9(Xgone, kProjBase + 21);
    REQUIRE(removed >= 0);
    Xgone.battlefield.erase(Xgone.battlefield.begin() + removed);
    const std::vector<Option> gone_menu = MenuQ9(Xgone, own, Window::EndStep);
    CHECK(LabelledQ9(gone_menu, "Aether Vial -> Phantasmal Image (copy Lord of Atlantis") == nullptr);
    CHECK(LabelledQ9(gone_menu, "Aether Vial -> Phantasmal Image (copy Llanowar Elves") != nullptr);
}

TEST_CASE("Duel Q9: Vialed Image copying Craterhoof projects its enter pump")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    OursQ9(own, X, "Llanowar Elves", 21);
    MineQ9(X, "Craterhoof Behemoth", 40);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));

    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    const Option* copy = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Craterhoof Behemoth");
    REQUIRE(copy != nullptr);
    GameState owner_after = own, active_after = X;
    copy->pay(owner_after);
    copy->pay_active(active_after);
    copy->resolve(active_after);
    const int oi = FindQ9(owner_after, 12), xi = FindQ9(active_after, kProjBase + 12);
    REQUIRE(oi >= 0);
    REQUIRE(xi >= 0);
    CHECK(owner_after.battlefield[static_cast<std::size_t>(oi)].card.m_name == "Craterhoof Behemoth");
    CHECK(owner_after.battlefield[static_cast<std::size_t>(oi)].copy_printed_name == "Phantasmal Image");
    CHECK(owner_after.battlefield[static_cast<std::size_t>(oi)].temp_power_bonus == 2);
    CHECK(active_after.battlefield[static_cast<std::size_t>(xi)].temp_power_bonus == 2);
    CHECK(owner_after.battlefield[static_cast<std::size_t>(FindQ9(owner_after, 21))].temp_power_bonus == 2);
    CHECK(active_after.battlefield[static_cast<std::size_t>(FindQ9(active_after, kProjBase + 21))].temp_power_bonus == 2);
}

TEST_CASE("Duel Q9: Vialed Image copying Hornet Queen projects all four tokens")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    MineQ9(X, "Hornet Queen", 40);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));

    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    const Option* copy = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Hornet Queen");
    REQUIRE(copy != nullptr);
    GameState owner_after = own, active_after = X;
    copy->pay(owner_after);
    copy->pay_active(active_after);
    copy->resolve(active_after);
    REQUIRE(FindQ9(owner_after, 12) >= 0);
    REQUIRE(FindQ9(active_after, kProjBase + 12) >= 0);
    int owner_tokens = 0, active_tokens = 0;
    for (const Permanent& p : owner_after.battlefield)
    { if (p.controller_index == 0 && p.is_token && CardHasSubtype(p.card, "Insect")) { ++owner_tokens; } }
    for (const Permanent& p : active_after.battlefield)
    { if (p.controller_index == 1 && p.is_token && CardHasSubtype(p.card, "Insect")) { ++active_tokens; } }
    CHECK(owner_tokens == 4);
    CHECK(active_tokens == 4);
}

TEST_CASE("Duel Q9: Vialed Image copying Elderscale Wurm gains life and keeps its damage floor")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    own.players[0].life = X.players[1].life = 3;
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    MineQ9(X, "Elderscale Wurm", 40);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));

    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    const Option* copy = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Elderscale Wurm");
    REQUIRE(copy != nullptr);
    GameState owner_after = own, active_after = X;
    copy->pay(owner_after);
    copy->pay_active(active_after);
    copy->resolve(active_after);
    CHECK(owner_after.players[0].life == 7);   // the copied enter trigger
    const int oi = FindQ9(owner_after, 12), xi = FindQ9(active_after, kProjBase + 12);
    REQUIRE(oi >= 0);
    REQUIRE(xi >= 0);
    CHECK(owner_after.battlefield[static_cast<std::size_t>(oi)].copy_printed_name == "Phantasmal Image");
    CHECK(active_after.battlefield[static_cast<std::size_t>(xi)].card.m_name == "Elderscale Wurm (opp)");

    GameState damaged = FreshQ9();
    const duel::Given projected = duel::Project(damaged, duel::Snapshot(owner_after));
    std::vector<duel::Msg> events;
    {
        duel::DuelLifeScope rec(damaged);
        damaged.players[1].life -= 10;
        damaged.MarkPlayerDealtDamage(1, 10, /*combat=*/true);
        events = duel::Diff(damaged, projected, duel::Channel::Full);
    }
    duel::Apply(owner_after, events);
    CHECK(owner_after.players[0].life == 7);   // still at the floor after ten damage
}

TEST_CASE("Duel Q9: a Vialed Worldspine Image dies into three Wurms but leaves Image in the graveyard")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    MineQ9(X, "Worldspine Wurm", 40);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));

    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    const Option* copy = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Worldspine Wurm");
    REQUIRE(copy != nullptr);
    GameState owner_after = own, active_after = X;
    copy->pay(owner_after);
    copy->pay_active(active_after);
    copy->resolve(active_after);
    const int oi = FindQ9(owner_after, 12), xi = FindQ9(active_after, kProjBase + 12);
    REQUIRE(oi >= 0);
    REQUIRE(xi >= 0);
    CHECK(owner_after.battlefield[static_cast<std::size_t>(oi)].card.m_name == "Worldspine Wurm");
    CHECK(active_after.battlefield[static_cast<std::size_t>(xi)].copy_printed_name == "Phantasmal Image");

    GameState targeted = owner_after;
    REQUIRE(SacrificeTargetedImageCopy(targeted, 12));
    REQUIRE(InZoneQ9(targeted.players[0].graveyard, 12));
    CHECK(std::find_if(targeted.players[0].graveyard.begin(), targeted.players[0].graveyard.end(),
        [](const Card& c) { return c.m_number == 12; })->m_name == "Phantasmal Image");
    int sacrificed_wurms = 0;
    for (const Permanent& p : targeted.battlefield)
    { if (p.controller_index == 0 && p.is_token && CardHasSubtype(p.card, "Wurm")) { ++sacrificed_wurms; } }
    CHECK(sacrificed_wurms == 3);

    GameState executor = owner_after;
    const int exec_image = FindQ9(executor, 12);
    REQUIRE(exec_image >= 0);
    executor.battlefield[static_cast<std::size_t>(exec_image)].temp_tough_bonus = -15;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(ai);
    MtgTestSeam::GeCheckSba(ge, executor);
    REQUIRE(InZoneQ9(executor.players[0].graveyard, 12));
    CHECK(std::find_if(executor.players[0].graveyard.begin(), executor.players[0].graveyard.end(),
        [](const Card& c) { return c.m_number == 12; })->m_name == "Phantasmal Image");
    int executor_wurms = 0;
    for (const Permanent& p : executor.battlefield)
    { if (p.controller_index == 0 && p.is_token && CardHasSubtype(p.card, "Wurm")) { ++executor_wurms; } }
    CHECK(executor_wurms == 3);

    GameState dying = FreshQ9();
    const duel::Given before = duel::Project(dying, duel::Snapshot(owner_after));
    const int projected_image = FindQ9(dying, kProjBase + 12);
    REQUIRE(projected_image >= 0);
    dying.battlefield[static_cast<std::size_t>(projected_image)].temp_tough_bonus = -15;
    CHECK(SbaKillDeadCreatures(dying, "zero toughness on the active side") == 1);
    for (const Permanent& p : dying.battlefield)
    {
        const bool token_wurm = p.is_token && CardHasSubtype(p.card, "Wurm");
        CHECK_FALSE(token_wurm);   // the projection has no death trigger
    }
    const std::vector<duel::Msg> events = duel::Diff(dying, before, duel::Channel::Full);
    CHECK(std::any_of(events.begin(), events.end(), [](const duel::Msg& m)
    { return m.kind == duel::MsgKind::Dies && m.number == 12; }));
    duel::Apply(owner_after, events);
    CHECK(FindQ9(owner_after, 12) < 0);
    REQUIRE(InZoneQ9(owner_after.players[0].graveyard, 12));
    CHECK(std::find_if(owner_after.players[0].graveyard.begin(), owner_after.players[0].graveyard.end(),
        [](const Card& c) { return c.m_number == 12; })->m_name == "Phantasmal Image");
    int wurms = 0;
    for (const Permanent& p : owner_after.battlefield)
    { if (p.controller_index == 0 && p.is_token && CardHasSubtype(p.card, "Wurm")) { ++wurms; } }
    CHECK(wurms == 3);
}

TEST_CASE("Duel Q9: a Vialed Emrakul Image has no printed graveyard-shuffle trigger")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    own.deck_has_gy_shuffle = true;
    own.players[0].graveyard.push_back(RealQ9("Forest", 70));
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    MineQ9(X, "Emrakul, the Aeons Torn", 40);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));

    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    const Option* copy = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Emrakul, the Aeons Torn");
    REQUIRE(copy != nullptr);
    GameState owner_after = own;
    copy->pay(owner_after);
    REQUIRE(FindQ9(owner_after, 12) >= 0);
    REQUIRE(SacrificeTargetedImageCopy(owner_after, 12));
    CHECK(InZoneQ9(owner_after.players[0].graveyard, 12));
    CHECK(InZoneQ9(owner_after.players[0].graveyard, 70));
    CHECK(owner_after.players[0].library.empty());

    GameState printed = FreshQ9();
    printed.deck_has_gy_shuffle = true;
    printed.players[0].graveyard.push_back(RealQ9("Forest", 71));
    MineQ9(printed, "Emrakul, the Aeons Torn", 72);
    SacrificePermanentAt(printed, 0, FindQ9(printed, 72));
    CHECK(printed.players[0].graveyard.empty());
    CHECK(InZoneQ9(printed.players[0].library, 71));
    CHECK(InZoneQ9(printed.players[0].library, 72));
}

TEST_CASE("Duel Q9: a Vialed Vaultborn Image keeps its watcher and dies into an artifact copy")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    own.deck_has_creature_enter_watcher = false;   // Merfolk's decklist has no printed watcher
    for (int n = 80; n < 83; ++n) { own.players[0].library.push_back(RealQ9("Forest", n)); }
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    MineQ9(X, "Vaultborn Tyrant", 40);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));

    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    const Option* copy = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Vaultborn Tyrant");
    REQUIRE(copy != nullptr);
    GameState owner_after = own, active_after = X;
    copy->pay(owner_after);
    copy->pay_active(active_after);
    copy->resolve(active_after);
    CHECK(owner_after.deck_has_creature_enter_watcher);
    CHECK(owner_after.players[0].life == 23);
    CHECK(owner_after.players[0].hand.size() == 1);
    const int xi = FindQ9(active_after, kProjBase + 12);
    REQUIRE(xi >= 0);
    CHECK(active_after.battlefield[static_cast<std::size_t>(xi)].card.m_name == "Vaultborn Tyrant (opp)");

    MineQ9(owner_after, "Worldspine Wurm", 50);
    FireEtbWatchers(owner_after, 0, FindQ9(owner_after, 50));
    CHECK(owner_after.players[0].life == 26);       // later power-four entrant
    CHECK(owner_after.players[0].hand.size() == 2);

    REQUIRE(SacrificeTargetedImageCopy(owner_after, 12));
    REQUIRE(InZoneQ9(owner_after.players[0].graveyard, 12));
    CHECK(std::find_if(owner_after.players[0].graveyard.begin(), owner_after.players[0].graveyard.end(),
        [](const Card& c) { return c.m_number == 12; })->m_name == "Phantasmal Image");
    CHECK(owner_after.players[0].life == 29);       // the token's own enter
    CHECK(owner_after.players[0].hand.size() == 3);
    int token_number = -1;
    for (const Permanent& p : owner_after.battlefield)
    {
        if (p.controller_index != 0 || !p.is_token || p.card.m_name != "Vaultborn Tyrant") { continue; }
        CHECK(p.card.HasType(CardType::Artifact));
        CHECK(CardHasSubtype(p.card, "Illusion"));
        CHECK(p.copy_printed_name == "Phantasmal Image");
        token_number = p.card.m_number;
    }
    REQUIRE(token_number >= 0);
    const duel::PublicView public_after = duel::Snapshot(owner_after);
    const auto projected_token = std::find_if(public_after.perms.begin(), public_after.perms.end(),
        [&](const duel::PubPerm& pp) { return pp.perm.card.m_number == kProjBase + token_number; });
    REQUIRE(projected_token != public_after.perms.end());
    CHECK(projected_token->perm.card.HasType(CardType::Artifact));
    REQUIRE(SacrificeTargetedImageCopy(owner_after, token_number));
    CHECK(FindQ9(owner_after, token_number) < 0);
    CHECK_FALSE(InZoneQ9(owner_after.players[0].graveyard, token_number));
    CHECK(owner_after.players[0].life == 29);       // a token death makes no replacement token
}

TEST_CASE("Duel Q9: a Vialed Incinerator Image arms damage tracking and keeps its trigger")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    MineQ9(X, "Chandra's Incinerator", 40);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));
    REQUIRE_FALSE(own.deck_tracks_noncombat_damage);
    REQUIRE_FALSE(X.deck_tracks_noncombat_damage);

    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    const Option* copy = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Chandra's Incinerator");
    REQUIRE(copy != nullptr);
    GameState owner_after = own, active_after = X;
    copy->pay(owner_after);
    copy->pay_active(active_after);
    copy->resolve(active_after);
    CHECK(owner_after.deck_tracks_noncombat_damage);
    CHECK(active_after.deck_tracks_noncombat_damage);
    const int xi = FindQ9(active_after, kProjBase + 12);
    REQUIRE(xi >= 0);
    CHECK(active_after.battlefield[static_cast<std::size_t>(xi)].card.m_name == "Chandra's Incinerator");
    CHECK(active_after.battlefield[static_cast<std::size_t>(xi)].copy_printed_name == "Phantasmal Image");

    // On the next turn, rebuilding the active projection must arm the watcher
    // even though Merfolk's printed decklist has no Incinerator.
    GameState next_active = FreshQ9();
    REQUIRE_FALSE(next_active.deck_tracks_noncombat_damage);
    (void)duel::Project(next_active, duel::Snapshot(owner_after));
    CHECK(next_active.deck_tracks_noncombat_damage);
    REQUIRE(FindQ9(next_active, kProjBase + 12) >= 0);
    Permanent projected_victim;
    projected_victim.card = RealQ9("Llanowar Elves", 62);
    projected_victim.controller_index = projected_victim.owner_index = 0;
    next_active.battlefield.push_back(projected_victim);
    RecordNoncombatDamageToPlayer(next_active, 1, 0, 3);
    CHECK(FindQ9(next_active, 62) < 0);

    Permanent victim;
    victim.card = RealQ9("Llanowar Elves", 61);
    victim.controller_index = victim.owner_index = 1;
    owner_after.battlefield.push_back(victim);
    RecordNoncombatDamageToPlayer(owner_after, 0, 1, 3);
    CHECK(FindQ9(owner_after, 61) < 0);   // the copied Incinerator's trigger killed the opponent's Elf
}

TEST_CASE("Duel Q9: off-turn Vialed Image searches Apex Altisaur fight chains on the active board")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    MineQ9(X, "Apex Altisaur", 41);
    MineQ9(X, "Llanowar Elves", 40);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));

    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    const std::string prefix = "Aether Vial -> Phantasmal Image (copy Apex Altisaur #41 opponent)";
    const auto exact = [&](const std::string& label)
    {
        return std::find_if(menu.begin(), menu.end(), [&](const Option& o) { return o.label == label; });
    };
    const auto decline = exact(prefix + " (fight AF)");
    const auto fight_elf = exact(prefix + " (fight AF40)");
    REQUIRE(decline != menu.end());
    REQUIRE(fight_elf != menu.end());

    GameState owner_declined = own, active_declined = X;
    decline->pay(owner_declined);
    decline->pay_active(active_declined);
    decline->resolve(active_declined);
    CHECK(FindQ9(active_declined, 40) >= 0);
    CHECK(FindQ9(active_declined, kProjBase + 12) >= 0);

    GameState owner_fought = own, active_fought = X;
    fight_elf->pay(owner_fought);
    fight_elf->pay_active(active_fought);
    fight_elf->resolve(active_fought);
    CHECK(FindQ9(owner_fought, 12) >= 0);
    CHECK(FindQ9(active_fought, 40) < 0);
    const int copied = FindQ9(active_fought, kProjBase + 12);
    REQUIRE(copied >= 0);
    CHECK(active_fought.battlefield[static_cast<std::size_t>(copied)].card.m_name.str() == "Apex Altisaur (opp)");
    CHECK(active_fought.battlefield[static_cast<std::size_t>(copied)].damage == 1);
    CHECK(FindQ9(active_fought, 41) >= 0);
}

TEST_CASE("Duel Q9: Image can copy a creature put by an earlier response this turn")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9(), prior_owner = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    // The first put has resolved in X, while its owner operation is still deferred.
    OursQ9(prior_owner, X, "Lord of Atlantis", 21);
    // The projection's observed stats are not copiable values.
    const int prior = FindQ9(X, kProjBase + 21);
    REQUIRE(prior >= 0);
    X.battlefield[static_cast<std::size_t>(prior)].card.m_power = 7;
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));
    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    const Option* copy = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Lord of Atlantis #21 ours)");
    REQUIRE(copy != nullptr);
    GameState owner_after = own, after = X;
    copy->pay(owner_after);
    copy->pay_active(after);
    copy->resolve(after);
    const int oi = FindQ9(owner_after, 12), xi = FindQ9(after, kProjBase + 12);
    REQUIRE(oi >= 0);
    REQUIRE(xi >= 0);
    CHECK(owner_after.battlefield[static_cast<std::size_t>(oi)].card.m_name.str() == "Lord of Atlantis");
    CHECK(owner_after.battlefield[static_cast<std::size_t>(oi)].card.m_power == 2);
    CHECK(after.battlefield[static_cast<std::size_t>(xi)].card.m_name.str() == "Lord of Atlantis (opp)");
}

TEST_CASE("Duel Q9: Vialed Image may copy an opposing legend without its cast trigger")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    MineQ9(X, "Emrakul, the Aeons Torn", 40);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));
    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    const Option* copy = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Emrakul, the Aeons Torn #40 opponent)");
    REQUIRE(copy != nullptr);
    GameState owner_after = own, active_after = X;
    copy->pay(owner_after);
    copy->pay_active(active_after);
    copy->resolve(active_after);
    const int oi = FindQ9(owner_after, 12), xi = FindQ9(active_after, kProjBase + 12);
    REQUIRE(oi >= 0);
    REQUIRE(xi >= 0);
    CHECK(owner_after.battlefield[static_cast<std::size_t>(oi)].card.m_name.str() == "Emrakul, the Aeons Torn");
    CHECK(active_after.battlefield[static_cast<std::size_t>(xi)].copy_printed_name.str() == "Phantasmal Image");

    // Copying a legend we already control is legal, but the current projection does not carry the
    // old object's legend-rule removal. That choice stays outside this menu until it does.
    OursQ9(own, X, "Emrakul, the Aeons Torn", 41);
    const std::vector<Option> conflict = MenuQ9(X, own, Window::EndStep);
    CHECK(LabelledQ9(conflict, "Aether Vial -> Phantasmal Image (copy Emrakul") == nullptr);
}

TEST_CASE("Duel Q9: off-turn Vialed Image copies a lord after blockers")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    OursQ9(own, X, "Lord of Atlantis", 21);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));
    MineQ9(X, "Llanowar Elves", 40);
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    std::vector<std::vector<int>> blocks{{ FindQ9(X, kProjBase + 21) }};
    site.blocks = &blocks;
    duelresp::MenuCtx ctx;
    ctx.window = Window::AfterBlockers;
    ctx.active = &X;
    ctx.owner = &own;
    ctx.site = &site;
    std::vector<Option> menu;
    opresp::Menu(ctx, menu);
    CHECK(CountLabelledQ9(menu, "Aether Vial -> Phantasmal Image") == 1);
    CHECK(LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Lord of Atlantis") != nullptr);
}

TEST_CASE("Duel Q9: active-side Image Vial put copies a lord after blockers")
{
    LoadQ9();
    GameState active = FreshQ9();
    MineQ9(active, "Aether Vial", 5, false, /*charge=*/2);
    MineQ9(active, "Silvergill Adept", 6);
    MineQ9(active, "Lord of Atlantis", 7);
    MineQ9(active, "Apex Altisaur", 9);  // its fight needs a different resolution route
    active.players[0].hand.push_back(RealQ9("Phantasmal Image", 8));
    CHECK((opresp::ActiveWindows(active) & WindowBit(Window::AfterBlockers)) != 0u);

    std::vector<int> attackers{ FindQ9(active, 6) };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &attackers;
    std::vector<Option> menu;
    opresp::ActivePuts(active, site, menu);
    REQUIRE(menu.size() == 1);
    CHECK(menu[0].label == "Aether Vial -> Phantasmal Image (copy Lord of Atlantis #7)");

    GameState after = active;
    menu[0].pay_active(after);
    const int ii = FindQ9(after, 8);
    REQUIRE(ii >= 0);
    const Permanent& image = after.battlefield[static_cast<std::size_t>(ii)];
    CHECK(image.card.m_name.str() == "Lord of Atlantis");
    CHECK(image.copy_printed_name.str() == "Phantasmal Image");
    CHECK(CardHasSubtype(image.card, "Illusion"));
    CHECK(after.battlefield[static_cast<std::size_t>(FindQ9(after, 5))].tapped);
    CHECK_FALSE(InZoneQ9(after.players[0].hand, 8));
}

TEST_CASE("Duel Q9: active-side Image can copy an opposing projected lord's printed face")
{
    LoadQ9();
    GameState active = FreshQ9(), opposing = FreshQ9();
    MineQ9(active, "Aether Vial", 5, false, /*charge=*/2);
    MineQ9(active, "Silvergill Adept", 6);
    OursQ9(opposing, active, "Lord of Atlantis", 7);
    const int source = FindQ9(active, kProjBase + 7);
    REQUIRE(source >= 0);
    active.battlefield[static_cast<std::size_t>(source)].card.m_power = 7;
    active.players[0].hand.push_back(RealQ9("Phantasmal Image", 8));
    std::vector<int> attackers{ FindQ9(active, 6) };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &attackers;
    std::vector<Option> menu;
    opresp::ActivePuts(active, site, menu);
    REQUIRE(menu.size() == 1);
    CHECK(menu[0].label == "Aether Vial -> Phantasmal Image (copy Lord of Atlantis #7)");
    GameState after = active;
    menu[0].pay_active(after);
    const int ii = FindQ9(after, 8);
    REQUIRE(ii >= 0);
    CHECK(after.battlefield[static_cast<std::size_t>(ii)].card.m_name.str() == "Lord of Atlantis");
    CHECK(after.battlefield[static_cast<std::size_t>(ii)].card.m_power == 2);
}

namespace
{
struct SubsetQ9Provider : GenericProvider
{
    bool OffersPutSubset(const GameState&, int, const CardDefinition&) const override { return true; }
};
}  // namespace

TEST_CASE("Duel sweep S1: a Vialed Image copying Ghalta puts our hand and fans its hold-back")
{
    LoadQ9();
    GameState own = FreshQ9(), X = FreshQ9();
    OursQ9(own, X, "Aether Vial", 20, false, /*charge=*/2);
    MineQ9(X, "Ghalta, Stampede Tyrant", 40);
    own.players[0].hand.push_back(RealQ9("Phantasmal Image", 12));
    own.players[0].hand.push_back(RealQ9("Kumena's Speaker", 13));
    own.players[0].hand.push_back(RealQ9("Master of the Pearl Trident", 14));

    // No sweeper (the default provider): the copied trigger puts all, as every goldfish Ghalta does.
    const std::vector<Option> menu = MenuQ9(X, own, Window::EndStep);
    CHECK(CountLabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Ghalta, Stampede Tyrant") == 1);
    const Option* copy = LabelledQ9(menu, "Aether Vial -> Phantasmal Image (copy Ghalta, Stampede Tyrant");
    REQUIRE(copy != nullptr);
    GameState owner_after = own, active_after = X;
    copy->pay(owner_after);
    copy->pay_active(active_after);
    copy->resolve(active_after);
    const int oi = FindQ9(owner_after, 12);
    REQUIRE(oi >= 0);
    CHECK(owner_after.battlefield[static_cast<std::size_t>(oi)].card.m_name == "Ghalta, Stampede Tyrant");
    CHECK(FindQ9(owner_after, 13) >= 0);
    CHECK(FindQ9(owner_after, 14) >= 0);
    CHECK(FindQ9(active_after, kProjBase + 13) >= 0);   // the entrants are projected into the active state
    CHECK(FindQ9(active_after, kProjBase + 14) >= 0);

    // Against a sweeper (OffersPutSubset): put all plus each held subset, and a held card stays in hand.
    static const SubsetQ9Provider prov;
    own.m_provider = &prov;
    const std::vector<Option> fan = MenuQ9(X, own, Window::EndStep);
    CHECK(CountLabelledQ9(fan, "Aether Vial -> Phantasmal Image (copy Ghalta, Stampede Tyrant") == 4);
    const Option* held = nullptr;
    for (const Option& o : fan)
    {
        if (o.label.find("copy Ghalta") != std::string::npos && o.label.find("(hold 3)") != std::string::npos)
        { held = &o; }
    }
    REQUIRE(held != nullptr);
    GameState held_after = own;
    held->pay(held_after);
    CHECK(FindQ9(held_after, 12) >= 0);
    CHECK(FindQ9(held_after, 13) < 0);
    CHECK(FindQ9(held_after, 14) < 0);
    CHECK(held_after.players[0].hand.size() == 2);
}
