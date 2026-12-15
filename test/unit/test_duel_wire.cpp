// The duel wire protocol v1 (src/duel/DuelWire.h; docs/design/duel-protocol-v1.md): every message type round-trips,
// Encode(Decode(Encode(x))) == Encode(x), and the decoded value equals the original member for member.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelWire.h"
#include "runner/GoldFishRunner.h"

#include <string>
#include <vector>

using duel::wire::json;

namespace
{
void EnsureWireCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

// A real game state: Enchanted Evening's opening hand put onto the battlefield, with assorted public fields set, and
// Goblins' hand projected in as the other side.
GameState RichState()
{
    EnsureWireCards();
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const Decklist gob = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Goblins/Goblins.cod"));
    GameState s = GoldFishRunner::SetupGame(ee, 11, 3);
    GameState o = GoldFishRunner::SetupGame(gob, 12, 3);
    // SetupGame deals no hand (the mulligan step draws it): draw the openers here, or the loops below see nothing.
    REQUIRE(s.players[0].library.DrawN(7, s.players[0].hand) == 7);
    REQUIRE(o.players[0].library.DrawN(7, o.players[0].hand) == 7);
    int k = 0;
    for (const Card& c : s.players[0].hand)
    {
        Permanent p;
        p.card = c;
        p.tapped = (k % 2) == 0;
        p.damage = k % 3;
        p.temp_power_bonus = k;
        p.fade_counters = (k == 1) ? 4 : 0;
        if (k == 2) { p.counters.Add(Counter::Type::PlusOnePlusOne, 2); p.counters.Add(Counter::Type::Coin, 1); }
        if (k == 3) { p.attacks_b1 = true; p.landfall_resolved_once = true; p.copy_printed_name = "Grizzly Bears"; }
        s.battlefield.push_back(p);
        ++k;
    }
    for (const Card& c : o.players[0].hand)
    {
        Permanent p;
        p.card = c;
        o.battlefield.push_back(p);
    }
    duel::Project(s, duel::Snapshot(o));
    s.players[0].graveyard.push_back(s.players[0].library.front());
    s.players[0].life = 13;
    s.players[0].poison_counters = 2;
    s.turn_number = 5;
    return s;
}
}  // namespace

TEST_CASE("Duel wire: hex64 round-trips the full 64 bits")
{
    for (std::uint64_t v : { std::uint64_t{ 0 }, std::uint64_t{ 1 }, std::uint64_t{ 0x9E3779B97F4A7C15ull }, ~std::uint64_t{ 0 } })
    { CHECK(duel::wire::FromHex64(duel::wire::Hex64(v)) == v); }
}

TEST_CASE("Duel wire: Card and Permanent round-trip member for member")
{
    const GameState s = RichState();
    REQUIRE(s.battlefield.size() >= 8);
    for (const Permanent& p : s.battlefield)
    {
        const json j = duel::wire::PermToJson(p);
        const Permanent q = duel::wire::PermFromJson(j);
        CHECK(duel::wire::PermToJson(q) == j);
        CHECK(q.card.m_name.str() == p.card.m_name.str());
        CHECK(q.card.m_name_hash == p.card.m_name_hash);
        CHECK(q.card.m_number == p.card.m_number);
        CHECK(q.card.m_type_mask == p.card.m_type_mask);
        CHECK(q.card.m_supertype_mask == p.card.m_supertype_mask);
        CHECK(q.card.m_color_mask == p.card.m_color_mask);
        CHECK(q.card.m_keyword_mask == p.card.m_keyword_mask);
        CHECK(q.card.m_power == p.card.m_power);
        CHECK(q.card.m_toughness == p.card.m_toughness);
        CHECK(q.card.m_mana_cost == p.card.m_mana_cost);
        CHECK(q.card.m_subtypes == p.card.m_subtypes);
        CHECK(q.tapped == p.tapped);
        CHECK(q.damage == p.damage);
        CHECK(q.counters == p.counters);
        CHECK(q.fade_counters == p.fade_counters);
        CHECK(q.attacks_b1 == p.attacks_b1);
        CHECK(q.copy_printed_name.str() == p.copy_printed_name.str());
        CHECK(q.controller_index == p.controller_index);
        CHECK(q.def_absent == p.def_absent);
    }
}

TEST_CASE("Duel wire: PublicView round-trips, the E8 library included")
{
    GameState s = RichState();
    s.active_player_index = 0;
    duel::PublicView v = duel::Snapshot(s);
    v.has_library = true;
    v.library = duel::HiddenLibrary(s, 77);
    v.searched = true;
    const json j = duel::wire::ViewToJson(v);
    const duel::PublicView w = duel::wire::ViewFromJson(json::parse(j.dump()));
    CHECK(duel::wire::ViewToJson(w) == j);
    CHECK(w.perms.size() == v.perms.size());
    CHECK(w.library.size() == v.library.size());
    CHECK(w.searched);
    CHECK(w.life == v.life);
}

TEST_CASE("Duel wire: every Msg kind round-trips, gifts and life events included")
{
    const GameState s = RichState();
    for (int k = 0; k <= static_cast<int>(duel::MsgKind::Island); ++k)
    {
        duel::Msg m;
        m.kind = static_cast<duel::MsgKind>(k);
        m.number = 700000 + k;
        m.amount = -k;
        m.name = "card " + std::to_string(k);
        m.link = k * 3;
        m.src_life = 20 - k;
        if (m.kind == duel::MsgKind::Gift) { m.gift = s.battlefield.front(); }
        if (m.kind == duel::MsgKind::Life)
        {
            m.life_ev.push_back(DuelLifeEv{ DuelLifeEv::Damage, DuelLifeEv::kCombat, 3 });
            m.life_ev.push_back(DuelLifeEv{ DuelLifeEv::Gain, 0, 2 });
            m.life_ev.push_back(DuelLifeEv{ DuelLifeEv::SourceDealt, DuelLifeEv::kUnpreventable, 1 });
        }
        const json j = duel::wire::MsgToJson(m);
        const duel::Msg r = duel::wire::MsgFromJson(json::parse(j.dump()));
        CHECK(duel::wire::MsgToJson(r) == j);
        CHECK(r.kind == m.kind);
        CHECK(r.life_ev == m.life_ev);
        CHECK(r.link == m.link);
    }
}

TEST_CASE("Duel wire: Given, Plan, CombatView and the export round-trip")
{
    GameState s = RichState();
    duel::Given g;
    g.life = 7;
    g.perms = { { 700003, true }, { 700009, false } };
    g.linked = { { 700012, 56 } };
    g.library = { 700040, 700041 };
    g.island = { 700005 };
    const json gj = duel::wire::GivenToJson(g);
    CHECK(duel::wire::GivenToJson(duel::wire::GivenFromJson(gj)) == gj);

    ctrlblock::Plan p;
    p.by_atk = { { 700003 }, {}, { 700004, 700005 } };
    CHECK(duel::wire::PlanFromJson(duel::wire::PlanToJson(p)).by_atk == p.by_atk);

    const duel::wire::CombatView cv = duel::wire::CombatOf(s, { 0, 2 }, 1, 1);
    const json cj = duel::wire::CombatToJson(cv);
    const duel::wire::CombatView cr = duel::wire::CombatFromJson(cj);
    CHECK(duel::wire::CombatToJson(cr) == cj);
    CHECK(duel::wire::IndicesOf(s, cr.atk) == std::vector<int>{ 0, 2 });

    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const duel::wire::PublicExport e = duel::wire::ExportOf(s, ee.mainboard, "decks/Enchanted Evening/Enchanted Evening.cod");
    const json ej = duel::wire::ExportToJson(e);
    const duel::wire::PublicExport er = duel::wire::ExportFromJson(json::parse(ej.dump()));
    CHECK(duel::wire::ExportToJson(er) == ej);
    CHECK(er.perms.size() == s.battlefield.size());
    CHECK(er.seat[0].hand_n == static_cast<int>(s.players[0].hand.size()));
    CHECK(er.seat[0].library_n == static_cast<int>(s.players[0].library.size()));
    // The unseen pool is the list minus the exporter's public cards: here the battlefield (the opening hand) and the
    // graveyard card, so it holds exactly library + hand.
    CHECK(static_cast<int>(er.unseen.size()) == static_cast<int>(ee.mainboard.size()) - 7 - 1);
}

TEST_CASE("Duel wire: every patch edit round-trips")
{
    const GameState s = RichState();
    using duel::wire::Edit;
    for (int k = 0; k <= static_cast<int>(Edit::Op::Perm); ++k)
    {
        Edit e;
        e.op = static_cast<Edit::Op>(k);
        e.n = 56;
        e.wave = 700077;
        e.linked = true;
        e.amount = -3;
        e.p = -2;
        e.t = -2;
        e.seat = 1;
        e.counter = Counter::Type::MinusOneMinusOne;
        e.perm = s.battlefield.back();
        const json j = duel::wire::EditToJson(e);
        CHECK(duel::wire::EditToJson(duel::wire::EditFromJson(json::parse(j.dump()))) == j);
    }
}

TEST_CASE("Duel wire: an unknown name is a protocol gap, never a silent default")
{
    json c = { { "name", "Grizzly Bears" }, { "n", 3 }, { "kw", json::array({ "Telepathy" }) } };
    CHECK_THROWS_AS(duel::wire::CardFromJson(c), duel::wire::ProtocolGap);
    json m = { { "kind", "Annex" }, { "number", 1 }, { "amount", 0 }, { "name", "" } };
    CHECK_THROWS_AS(duel::wire::MsgFromJson(m), duel::wire::ProtocolGap);
}

TEST_CASE("Duel wire: a StackEntry round-trips, permanent targets re-found by card number")
{
    const GameState s = RichState();
    REQUIRE(s.battlefield.size() >= 3);
    StackEntry e{};
    e.type = StackEntry::EntryType::Spell;
    e.source = s.players[0].hand.empty() ? s.battlefield[0].card : s.players[0].hand[0];
    e.controller_index = 0;
    e.cast_with_flashback = true;
    e.targets.push_back(Target{ Target::Type::Permanent, -1, 2, -1 });
    e.targets.push_back(Target{ Target::Type::Player, 1, -1, -1 });
    e.chosen_x = 3;
    e.splice_count = 1;
    e.tutor_target = "Island";
    e.cast_from_hand = false;
    e.enchant_target = s.battlefield[1].card.m_number;
    e.scry_pin = 2;
    e.land_put_credit.green = 1;
    e.land_put_credit.wild_c = 2;
    e.is_copy = true;
    const json j = duel::wire::StackEntryToJson(s, e);
    CHECK(j.at("targets")[0].at("perm").get<int>() == s.battlefield[2].card.m_number);
    {
        // Card::m_def is a lazily resolved memo inside the defaulted operator==: resolve it on both sides first.
        StackEntry got = duel::wire::StackEntryFromJson(s, json::parse(j.dump()));
        (void)CardDatabase::Instance().LookupCached(got.source);
        (void)CardDatabase::Instance().LookupCached(e.source);
        CHECK(got == e);
    }
    // On a receiver whose battlefield is in another order, the target is re-found by number.
    GameState r = s;
    std::swap(r.battlefield[0], r.battlefield[2]);
    CHECK(duel::wire::StackEntryFromJson(r, j).targets[0].permanent_index == 0);
    // A target the receiver does not hold is a protocol gap.
    GameState gone = s;
    gone.battlefield.erase(gone.battlefield.begin() + 2);
    CHECK_THROWS_AS(duel::wire::StackEntryFromJson(gone, j), duel::wire::ProtocolGap);
    // A default entry round-trips too (every member at its default).
    const StackEntry d{};
    CHECK(duel::wire::StackEntryFromJson(s, duel::wire::StackEntryToJson(s, d)) == d);
}

TEST_CASE("Duel wire: public stack descriptors omit resolution choices but keep cast choices")
{
    GameState s = RichState();
    StackEntry e{};
    e.type = StackEntry::EntryType::Spell;
    e.source = s.battlefield[0].card;
    e.controller_index = 0;
    e.chosen_x = 3;
    e.splice_count = 1;
    e.targets.push_back(Target{ Target::Type::Player, 1, -1, -1 });
    e.devour_count = 2;
    e.ponder_keep = 1;
    e.tutor_target = "Island";
    e.chosen_float_color = "blue";
    e.land_put_credit.green = 1;
    e.dies_tuck = 1;
    e.legend_keep = 2;
    e.scry_pin = 1;
    e.browbeat_flip = 1;
    const json full = duel::wire::StackEntryToJson(s, e);
    const json public_entry = duel::wire::PublicStackEntryToJson(s, e);
    for (const char* key : { "devour", "ponder_keep", "tutor_target", "float_color", "land_put_credit",
                             "dies_tuck", "legend_keep", "scry_pin", "browbeat_flip" })
    {
        CHECK(full.contains(key));
        CHECK_FALSE(public_entry.contains(key));
    }
    CHECK(public_entry.at("x") == 3);
    CHECK(public_entry.at("splice") == 1);
    CHECK(public_entry.at("targets") == full.at("targets"));
    s.stack.push_back(e);
    const auto exported = duel::wire::ExportOf(s, {}, "test");
    REQUIRE(exported.stack.size() == 1);
    CHECK(exported.stack[0] == public_entry);
    CHECK(s.stack[0].tutor_target == "Island");

    // The burn pin carries an announced target. A private prefix on the same
    // overloaded field must not hide the target from the response menu.
    const CardDefinition* bolt = CardDatabase::Instance().Lookup("Lightning Bolt");
    REQUIRE(bolt != nullptr);
    e.source = bolt->card;
    e.source.m_number = 12345;
    e.tutor_target = "private-choice|@burn/12/-2/-1";
    CHECK(duel::wire::PublicStackEntryToJson(s, e).at("tutor_target") == "@burn/12/-2/-1");
    const CardDefinition* loam = CardDatabase::Instance().Lookup("Life from the Loam");
    REQUIRE(loam != nullptr);
    e.source = loam->card;
    e.source.m_number = 12346;
    e.tutor_target = "101,102";
    CHECK(duel::wire::PublicStackEntryToJson(s, e).at("tutor_target") == "101,102");

    const CardDefinition* alchemist = CardDatabase::Instance().Lookup("Galvanic Alchemist");
    REQUIRE(alchemist != nullptr);
    e.source = alchemist->card;
    e.chosen_x = 77;   // a soulbond partner pin, not an X cost
    CHECK_FALSE(duel::wire::PublicStackEntryToJson(s, e).contains("x"));
    const CardDefinition* chaser = CardDatabase::Instance().Lookup("Nova Chaser");
    REQUIRE(chaser != nullptr);
    e.source = chaser->card;
    e.enchant_target = 88;   // champion exile choice on entering
    CHECK_FALSE(duel::wire::PublicStackEntryToJson(s, e).contains("enchant_target"));
    const CardDefinition* expropriate = CardDatabase::Instance().Lookup("Expropriate");
    REQUIRE(expropriate != nullptr);
    e.source = expropriate->card;
    CHECK_FALSE(duel::wire::PublicStackEntryToJson(s, e).contains("x"));
    CHECK_FALSE(duel::wire::PublicStackEntryToJson(s, e).contains("enchant_target"));
    const CardDefinition* felidar = CardDatabase::Instance().Lookup("Felidar Guardian");
    REQUIRE(felidar != nullptr);
    e.source = felidar->card;
    e.chosen_x = 0;   // a searched decline must also be hidden
    e.enchant_target = 77;
    CHECK_FALSE(duel::wire::PublicStackEntryToJson(s, e).contains("x"));
    CHECK_FALSE(duel::wire::PublicStackEntryToJson(s, e).contains("enchant_target"));
    const CardDefinition* hydra = CardDatabase::Instance().Lookup("Voracious Hydra");
    REQUIRE(hydra != nullptr);
    e.source = hydra->card;
    e.chosen_x = 4;   // this X is announced and paid at cast
    CHECK(duel::wire::PublicStackEntryToJson(s, e).at("x") == 4);
    const CardDefinition* scarhide = CardDatabase::Instance().Lookup("Gnarled Scarhide");
    REQUIRE(scarhide != nullptr);
    e.source = scarhide->card;
    e.bestow = true;
    CHECK(duel::wire::PublicStackEntryToJson(s, e).at("enchant_target") == 77);
}

TEST_CASE("Duel wire: a face-down identity stays private on public routes")
{
    GameState s = RichState();
    const CardDefinition* face = CardDatabase::Instance().Lookup("Den Protector (Face-down)");
    REQUIRE(face != nullptr);
    REQUIRE(CardDatabase::Instance().Lookup("Face-down creature") != nullptr);
    Permanent p;
    p.card = face->card;
    p.card.m_number = 77;
    p.owner_index = 0;
    p.controller_index = 0;
    REQUIRE(CardDatabase::Instance().LookupCached(p.card) == face);
    Card public_card = p.card;
    duel::wire::HideFaceDownCardIdentity(public_card);
    CHECK(CardDatabase::Instance().LookupCached(public_card)
          == CardDatabase::Instance().Lookup("Face-down creature"));
    s.battlefield = { p };

    StackEntry spell;
    spell.type = StackEntry::EntryType::Spell;
    spell.source = p.card;
    spell.controller_index = 0;
    spell.face_up_on_resolve = true;
    spell.tutor_target = "Island";
    s.stack = { spell };

    const json full_perm = duel::wire::PermToJson(p);
    const json full_spell = duel::wire::StackEntryToJson(s, spell);
    CHECK(full_perm.at("card").at("name") == "Den Protector (Face-down)");
    CHECK(full_spell.at("source").at("name") == "Den Protector (Face-down)");
    CHECK(full_spell.at("face_up") == true);

    const json view = duel::wire::ViewToJson(duel::Snapshot(s));
    CHECK(view.at("perms").at(0).at("card").at("name") == "Face-down creature");
    const json public_spell = duel::wire::PublicStackEntryToJson(s, spell);
    CHECK(public_spell.at("source").at("name") == "Face-down creature");
    CHECK_FALSE(public_spell.contains("face_up"));
    CHECK_FALSE(public_spell.contains("tutor_target"));
    duel::Msg msg;
    msg.kind = duel::MsgKind::Tap;
    msg.name = "Den Protector (Face-down)";
    CHECK(duel::wire::MsgToJson(msg).at("name") == "Face-down creature");
    duel::wire::Edit edit;
    edit.op = duel::wire::Edit::Op::Perm;
    edit.perm = p;
    CHECK(duel::wire::EditToJson(edit).at("perm").at("card").at("name") == "Face-down creature");

    const CardDefinition* den = CardDatabase::Instance().Lookup("Den Protector");
    REQUIRE(den != nullptr);
    Card real = den->card;
    real.m_number = 77;
    const CardDefinition* firecat = CardDatabase::Instance().Lookup("Blistering Firecat");
    REQUIRE(firecat != nullptr);
    const json exp = duel::wire::ExportToJson(duel::wire::ExportOf(s, { real, firecat->card }, "morph"));
    CHECK(exp.at("perms").at(0).at("card").at("name") == "Face-down creature");
    CHECK(exp.at("stack").at(0).at("source").at("name") == "Face-down creature");
    CHECK(exp.at("unseen") == json::array({ "Blistering Firecat", "Den Protector" }));
    CHECK(s.battlefield[0].card.m_name.str() == "Den Protector (Face-down)");
    CHECK(s.stack[0].source.m_name.str() == "Den Protector (Face-down)");
    s.battlefield.clear();
    const json stack_only = duel::wire::ExportToJson(duel::wire::ExportOf(s, { real, firecat->card }, "morph"));
    CHECK(stack_only.at("unseen") == exp.at("unseen"));
    // The unseen counts must be identical whichever of two Morph cards is the hidden face.
    const CardDefinition* firecat_face = CardDatabase::Instance().Lookup("Blistering Firecat (Face-down)");
    REQUIRE(firecat_face != nullptr);
    s.stack[0].source = firecat_face->card;
    s.stack[0].source.m_number = 77;
    const json alternate = duel::wire::ExportToJson(duel::wire::ExportOf(s, { real, firecat->card }, "morph"));
    CHECK(alternate.at("unseen") == stack_only.at("unseen"));
}

TEST_CASE("Duel wire: a previously revealed face-down identity stays known")
{
    GameState s = RichState();
    const CardDefinition* face = CardDatabase::Instance().Lookup("Den Protector (Face-down)");
    const CardDefinition* den = CardDatabase::Instance().Lookup("Den Protector");
    const CardDefinition* firecat = CardDatabase::Instance().Lookup("Blistering Firecat");
    REQUIRE(face != nullptr);
    REQUIRE(den != nullptr);
    REQUIRE(firecat != nullptr);
    Permanent p;
    p.card = face->card;
    p.card.m_number = 77;
    p.card.m_public_known = true;
    p.owner_index = p.controller_index = 0;
    s.battlefield = { p };
    StackEntry spell;
    spell.type = StackEntry::EntryType::Spell;
    spell.source = p.card;
    spell.controller_index = 0;
    s.stack = { spell };

    Card visible = p.card;
    duel::wire::HideFaceDownCardIdentity(visible);
    CHECK(visible.m_name.str() == "Den Protector (Face-down)");
    CHECK(duel::wire::ViewToJson(duel::Snapshot(s)).at("perms").at(0).at("card").at("name")
          == "Den Protector (Face-down)");
    CHECK(duel::wire::PublicStackEntryToJson(s, spell).at("source").at("name")
          == "Den Protector (Face-down)");
    Card real = den->card;
    real.m_number = 77;
    const json exp = duel::wire::ExportToJson(duel::wire::ExportOf(s, { real, firecat->card }, "morph"));
    CHECK(exp.at("perms").at(0).at("card").at("name") == "Den Protector (Face-down)");
    CHECK(exp.at("stack").at(0).at("source").at("name") == "Den Protector (Face-down)");
    CHECK(exp.at("unseen") == json::array({ "Blistering Firecat" }));
}
