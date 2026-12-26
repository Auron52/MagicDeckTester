// W3-TRIG: ward (E28, core/Ward.h), umbra armor at the simultaneous destroy (E26), reveal publicity (E27, done on the
// base: guarded here), and the trigger-window scaffolding (counterable S1 sites, TriggerWindowKinds). NOT BUILT when
// written (write-ahead): the integrator's first compile runs `mtg-test -tc='W3-TRIG*'`.
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HandEntry.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/Ward.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    s.active_player_index = 0;
    duel::PrepareDuelState(s);
    return s;
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

Permanent& Put(GameState& s, const std::string& name, int number, int ctrl = 0)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int Untapped(const GameState& s, int ctrl)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == ctrl && p.card.IsLand() && !p.tapped) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("W3-TRIG E28: ward cost params parse on the ward cards")
{
    Load();
    const CardDefinition* hydra = CardDatabase::Instance().Lookup("Neverwinter Hydra");
    const CardDefinition* brute = CardDatabase::Instance().Lookup("Moonrage Brute");
    const CardDefinition* raub = CardDatabase::Instance().Lookup("Raubahn, Bull of Ala Mhigo");
    const CardDefinition* kite = CardDatabase::Instance().Lookup("Kitesail Larcenist");
    REQUIRE(hydra != nullptr);
    REQUIRE(brute != nullptr);
    REQUIRE(raub != nullptr);
    REQUIRE(kite != nullptr);
    CHECK(hydra->params.ward_mana == 4);
    CHECK(brute->params.ward_life == 3);
    CHECK(raub->params.ward_life_power);
    CHECK(kite->params.ward_mana == 1);
    const CardDefinition* elves = CardDatabase::Instance().Lookup("Llanowar Elves");
    REQUIRE(elves != nullptr);
    CHECK(elves->params.ward_mana == 0);
    CHECK_FALSE(elves->params.ward_life_power);
}

TEST_CASE("W3-TRIG E28: the active controller pays a mana ward when it can, else its effect is countered")
{
    Load();
    GameState s = Fresh();
    Put(s, "Neverwinter Hydra", 900, /*ctrl=*/1);   // the opponent's (a duel projection's controller)
    for (int k = 0; k < 3; ++k) { Put(s, "Forest", 10 + k, 0); }
    // Three lands: ward {4} cannot be paid -> countered, nothing tapped.
    CHECK_FALSE(ward::Settle(s, 0, 900, ward::Via::SpellAnyTarget));
    CHECK(Untapped(s, 0) == 3);
    // Four lands: paid, every land tapped.
    Put(s, "Forest", 13, 0);
    CHECK(ward::Settle(s, 0, 900, ward::Via::SpellAnyTarget));
    CHECK(Untapped(s, 0) == 0);
    // Our own Hydra: ward reacts only to an opponent's effect (CR 702.21a).
    GameState t = Fresh();
    Put(t, "Neverwinter Hydra", 901, 0);
    CHECK(ward::Settle(t, 0, 901, ward::Via::SpellAnyTarget));
    // An absent target owes nothing (CR 608.2b is the effect's business).
    CHECK(ward::Settle(t, 0, 12345, ward::Via::SpellAnyTarget));
}

TEST_CASE("W3-TRIG E28: life ward -- paid while it leaves the payer above 0; Raubahn's reads its power")
{
    Load();
    GameState s = Fresh();
    Put(s, "Moonrage Brute", 902, 1);
    s.players[0].life = 10;
    CHECK(ward::Settle(s, 0, 902, ward::Via::Ability));
    CHECK(s.players[0].life == 7);
    s.players[0].life = 3;
    CHECK_FALSE(ward::Settle(s, 0, 902, ward::Via::Ability));   // paying 3 of 3 would lose the game: declined, the effect countered
    CHECK(s.players[0].life == 3);
    GameState r = Fresh();
    Permanent& raub = Put(r, "Raubahn, Bull of Ala Mhigo", 903, 1);
    const int power = raub.EffectivePower();
    REQUIRE(power > 0);
    const ward::Cost c = ward::CostOf(r.battlefield[static_cast<std::size_t>(Find(r, 903))]);
    CHECK(c.life == power);
    CHECK(c.mana == 0);
}

TEST_CASE("W3-TRIG E28: a responder (not this state's active player) is countered unless it prepaid in its own state")
{
    Load();
    GameState X = Fresh();   // the active side's state: player 1 is the responder
    Put(X, "Neverwinter Hydra", 904, 0);
    for (int k = 0; k < 4; ++k) { Put(X, "Forest", 20 + k, 1); }   // its lands here are projections: never tapped for it
    CHECK_FALSE(ward::Settle(X, 1, 904, ward::Via::Spell));
    CHECK(Untapped(X, 1) == 4);
    const std::vector<int> paid{ 904 };
    {
        const ward::PrepaidScope scope(&paid);
        CHECK(ward::Settle(X, 1, 904, ward::Via::Spell));
    }
    bool ran = false;
    const auto wrapped = ward::WithPrepaid({ 904 }, [&ran](GameState& g) { ran = ward::Settle(g, 1, 904, ward::Via::Spell); });
    wrapped(X);
    CHECK(ran);
    CHECK(ward::t_prepaid == nullptr);   // the scope is gone
}

TEST_CASE("W3-TRIG E28 review: the searched decline branch counters even when payable, and leaves everything untouched")
{
    Load();
    GameState s = Fresh();
    Put(s, "Neverwinter Hydra", 907, 1);
    for (int k = 0; k < 4; ++k) { Put(s, "Forest", 60 + k, 0); }
    const long long declined = ward::t_declined;
    CHECK_FALSE(ward::Settle(s, 0, 907, ward::Via::EnterTrigger, /*decline=*/true));
    CHECK(Untapped(s, 0) == 4);
    CHECK(ward::t_declined == declined + 1);
    CHECK(ward::Settle(s, 0, 907, ward::Via::EnterTrigger));   // the pay branch of the same board
    CHECK(Untapped(s, 0) == 0);
    // No ward owed: `decline` is inert (the variant then duplicates the plain pin; the dedup drops it).
    GameState t = Fresh();
    Put(t, "Llanowar Elves", 908, 1);
    CHECK(ward::Settle(t, 0, 908, ward::Via::EnterTrigger, /*decline=*/true));
}

TEST_CASE("W3-TRIG E28 review: the Oblivion Ring decline pin round-trips and never collides with the plain pin")
{
    const std::string plain = ExileUntilLeavesPin(123);
    const std::string decl = ExileUntilLeavesPinDecliningWard(123);
    CHECK(plain == "OR123");
    CHECK(decl == "OR123D");
    CHECK(plain != decl);
    CHECK(ExileUntilLeavesPinTarget(plain) == 123);
    CHECK(ExileUntilLeavesPinTarget(decl) == 123);
    CHECK_FALSE(ExileUntilLeavesPinDeclinesWard(plain));
    CHECK(ExileUntilLeavesPinDeclinesWard(decl));
    CHECK_FALSE(ExileUntilLeavesPinDeclinesWard(""));
    CHECK(ExileUntilLeavesPinTarget("ORD") == 0);
    CHECK(ExileUntilLeavesPinTarget("OR12X") == 0);
}

TEST_CASE("W3-TRIG E28: Parallax Wave's exile of an opposing ward creature is countered when unpaid")
{
    Load();
    GameState s = Fresh();
    Put(s, "Parallax Wave", 905, 0);
    Put(s, "Neverwinter Hydra", 906, 1);
    CHECK(FadeExilePermanent(s, 0, 905, "Parallax Wave", 906, /*linked=*/true));
    CHECK(Find(s, 906) >= 0);   // still there: the ward trigger countered the ability
    for (int k = 0; k < 4; ++k) { Put(s, "Forest", 30 + k, 0); }
    CHECK(FadeExilePermanent(s, 0, 905, "Parallax Wave", 906, /*linked=*/true));
    CHECK(Find(s, 906) < 0);    // paid {4}: exiled
    CHECK(Untapped(s, 0) == 0);
}

TEST_CASE("W3-TRIG E26: umbra armor replaces a destroy (the Aura goes, the creature stays with its damage removed)")
{
    Load();
    GameState s = Fresh();
    Permanent& elf = Put(s, "Llanowar Elves", 910, 1);
    elf.damage = 1;
    Permanent& umbra = Put(s, "Hyena Umbra", 911, 1);
    umbra.aura_attached_to = 910;
    std::vector<DestroyedTogether> gone;
    std::vector<Permanent> unearth_left;
    DestroyRemoveTogether(s, { 910 }, "Wrath of God", gone, unearth_left);
    REQUIRE(Find(s, 910) >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 910))].damage == 0);
    CHECK(Find(s, 911) < 0);
    REQUIRE(gone.size() == 1);
    CHECK(gone[0].card.m_number == 911);
    // A state-based put (sba) is not a destroy: umbra does not apply (CR 704.5f).
    GameState t = Fresh();
    Put(t, "Llanowar Elves", 912, 1);
    Permanent& u2 = Put(t, "Hyena Umbra", 913, 1);
    u2.aura_attached_to = 912;
    std::vector<DestroyedTogether> gone2;
    DestroyRemoveTogether(t, { 912 }, "State-based action", gone2, unearth_left, /*sba=*/true);
    CHECK(Find(t, 912) < 0);
    // No umbra: destroyed as before.
    GameState v = Fresh();
    Put(v, "Llanowar Elves", 914, 1);
    std::vector<DestroyedTogether> gone3;
    DestroyRemoveTogether(v, { 914 }, "Wrath of God", gone3, unearth_left);
    CHECK(Find(v, 914) < 0);
    CHECK(gone3.size() == 1);
}

TEST_CASE("W3-TRIG E27 (done on the base): a tutored card entering the hand is public on a non-clairvoyant duel side")
{
    Load();
    GameState s = Fresh();
    const bool saved = duelhook::t_track_public;
    duelhook::t_track_public = true;
    EnterHand(s, 0, Real("Forest", 940), HandEntryReason::Tutor);
    EnterHand(s, 0, Real("Forest", 941), HandEntryReason::Draw);
    duelhook::t_track_public = saved;
    REQUIRE(s.players[0].hand.size() >= 2);
    CHECK(bool(s.players[0].hand[s.players[0].hand.size() - 2].m_public_known));
    CHECK_FALSE(bool(s.players[0].hand.back().m_public_known));
}

TEST_CASE("W3-TRIG trigger windows: closed on the base (no card answers a trigger); kind bits; counterable default")
{
    Load();
    GameState s = Fresh();
    for (int k = 0; k < 6; ++k) { Put(s, "Forest", 50 + k, 0); }
    CHECK(opresp::TriggerWindowKinds(s) == 0u);
    CHECK(duelresp::KindBit(duelhook::PrioritySite::Kind::CastTrigger) != 0u);
    CHECK((duelresp::kTrigKindsMask & duelresp::KindBit(duelhook::PrioritySite::Kind::Window)) == 0u);
    duelhook::PrioritySite site;
    CHECK_FALSE(site.counterable);
    CHECK_FALSE(site.countered);
    // The menu ignores a non-trigger point and is empty at a trigger point on the base.
    StackEntry obj;
    obj.type = StackEntry::EntryType::Triggered;
    site.kind = duelhook::PrioritySite::Kind::CastTrigger;
    site.object = &obj;
    duelresp::MenuCtx mc;
    mc.active = &s;
    mc.owner = &s;
    mc.site = &site;
    std::vector<duelresp::Option> out;
    opresp::TriggerMenu(mc, out);
    CHECK(out.empty());
}
