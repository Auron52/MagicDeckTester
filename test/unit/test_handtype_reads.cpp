// HAND / LIBRARY CARDS READ AS PLACEHOLDERS (2027-01-01; the follow-up of docs/design/placeholder-card-reads.md).
//
// In a real game every hand / library / graveyard Card is name-only (DeckLoader::MakePlaceholder): c.IsLand(),
// c.HasType(), c.m_mana_cost, c.m_power and CardHasSubtype(c, ...) are all false / empty on it. Each rule below read
// one of those straight off a zone card, so it never saw the card it is about. Every case builds the position with
// full cards, strips its zones to placeholders, and requires the same answer (plus the answer the rule's own
// comment calls for).
#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/KeepModel.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <fstream>
#include <initializer_list>
#include <string>
#include <vector>

namespace
{
const CardDefinition& HtDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card HtCard(const std::string& name, int number)
{
    Card c = HtDef(name).card;
    c.m_number = number;
    return c;
}
Card HtPlaceholder(const Card& full)
{
    Card c;
    c.m_name = full.m_name;
    c.RehashName();
    c.m_number = full.m_number;
    c.m_is_staged = full.m_is_staged;
    return c;
}
std::vector<Card> HtPlaceholders(const std::vector<Card>& full)
{
    std::vector<Card> out;
    for (const Card& c : full) { out.push_back(HtPlaceholder(c)); }
    return out;
}
// The same position as real play holds it.
GameState HtReal(const GameState& full)
{
    GameState s = full;
    for (Player& p : s.players)
    {
        for (Card& c : p.hand) { c = HtPlaceholder(c); }
        std::vector<Card> lib;
        for (const Card& c : p.library) { lib.push_back(HtPlaceholder(c)); }
        p.library.assign(lib.begin(), lib.end());
    }
    return s;
}
GameState HtState(const DecisionProvider& prov, std::initializer_list<const char*> board,
                  std::initializer_list<const char*> hand, std::initializer_list<const char*> library = {})
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.m_provider          = &prov;
    int n = 100;
    for (const char* name : board)
    {
        Permanent p;
        p.card = HtCard(name, n++);
        p.controller_index = p.owner_index = 0;
        p.entered_this_turn = false;
        s.battlefield.push_back(p);
    }
    n = 200;
    for (const char* name : hand) { s.players[0].hand.push_back(HtCard(name, n++)); }
    n = 300;
    std::vector<Card> lib;
    for (const char* name : library) { lib.push_back(HtCard(name, n++)); }
    s.players[0].library.assign(lib.begin(), lib.end());
    return s;
}
struct HtArm
{
    int slot; std::int8_t old;
    HtArm(int sl, int v) : slot(sl), old(heurarm::t_arm[sl]) { heurarm::t_arm[sl] = static_cast<std::int8_t>(v); }
    ~HtArm() { heurarm::t_arm[slot] = old; }
};
std::vector<std::string> HtShed(const DecisionProvider& prov, const GameState& s)
{
    std::vector<std::string> out;
    for (int i : prov.CleanupDiscardCandidates(s, nullptr)) { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    return out;
}
int HtPos(const std::vector<std::string>& v, const std::string& x)
{ return static_cast<int>(std::find(v.begin(), v.end(), x) - v.begin()); }
bool HtHas(const std::vector<std::string>& v, const std::string& x) { return std::find(v.begin(), v.end(), x) != v.end(); }
}   // namespace

TEST_CASE("Hand types: the burn scry counts the lands in hand and in the look")
{
    static const MidrangeBurnProvider mb;
    const GameState flood = HtReal(HtState(mb, { "Mountain", "Mountain", "Mountain" }, { "Mountain", "Mountain", "Mountain" }));
    const std::vector<Card> look{ HtCard("Mountain", 400), HtCard("Lightning Bolt", 401) };
    // Six lands against a goal of 3 to 5: the land goes away, the Bolt stays.
    CHECK(mb.TopDispositionPick(flood, HtPlaceholders(look), LookKind::Scry, -1).top_order == std::vector<int>{ 1 });
    // One land in all: the land is kept and drawn first.
    const GameState screw = HtReal(HtState(mb, { "Mountain" }, { "Lightning Bolt" }));
    CHECK(mb.TopDispositionPick(screw, HtPlaceholders({ look[1], look[0] }), LookKind::Scry, -1).top_order == std::vector<int>{ 1, 0 });
}

TEST_CASE("Hand types: paid Fireblast counts the land drop in hand")
{
    static const MidrangeBurnProvider mb;
    const GameState s = HtState(mb, { "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" }, { "Fireblast", "Mountain" });
    CHECK(mb.OffersPaidFireblastCast(s));
    CHECK(mb.OffersPaidFireblastCast(HtReal(s)));
    CHECK_FALSE(mb.OffersPaidFireblastCast(HtReal(HtState(mb, { "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" }, { "Fireblast" }))));
}

TEST_CASE("Hand types: the fixed trigger target keeps Exploration while we hold a land")
{
    static const KeepManaProvider km;
    auto front = [&](const GameState& s) { std::vector<int> r{ 0, 1 }; km.CastTriggerTargetFixedOrder(s, 0, false, r); return r.front(); };
    CHECK(front(HtReal(HtState(km, { "Exploration", "Forest" }, { "Forest" }))) == 1);
    CHECK(front(HtReal(HtState(km, { "Exploration", "Forest" }, {}))) == 0);
}

TEST_CASE("Hand types: Extra Turns' cleanup keeps the land drops it needs")
{
    static const ExtraTurnsProvider et;
    const GameState s = HtState(et, { "Snow-Covered Island", "Snow-Covered Island", "Snow-Covered Island" },
                                { "Snow-Covered Island", "Myriad Landscape", "Howling Mine", "Extraplanar Lens", "Mind Stone",
                                  "Time Warp", "Temporal Mastery", "Snow-Covered Island", "Nexus of Fate" });
    CHECK(HtShed(et, HtReal(s)) == HtShed(et, s));
}

TEST_CASE("Hand types: Venser's +2 Channeler drop counts the power of a creature in hand")
{
    static const FlickerProvider fl;
    GameState s = HtState(fl, { "Aether Channeler", "Wall of Omens" }, { "Thragtusk" });
    s.players[1].life = 60;   // two power is past the clock cap; the hand's five more bring the Bird into range
    auto left = [&](const GameState& g)
    {
        std::vector<const Permanent*> reps{ &g.battlefield[0], &g.battlefield[1] };
        fl.VenserPlus2ChannelerDrop(g, 0, reps);
        return reps.size();
    };
    CHECK(left(HtReal(s)) == 2);
    s.players[0].hand.clear();
    CHECK(left(HtReal(s)) == 1);
}

TEST_CASE("Hand types: the Flicker end step sees the land and the castable spell in hand")
{
    static const FlickerProvider fl;
    const HtArm on(heurarm::FLICKER_SITUATIONAL_BLINK, 1);
    auto opts = [&](const GameState& s)
    {
        std::vector<int> o{ 102, 103, DecisionProvider::kEndStepBlinkDeclineOption };
        fl.EndStepBlinkOptions(s, 0, 10, o, 0);
        return o;
    };
    // Forest, Forest + an Island to drop pay {2}{U}: no card is needed, so the draw wall is not offered beside Thragtusk.
    const GameState s = HtState(fl, { "Forest", "Forest", "Wall of Omens", "Thragtusk" }, { "Aether Channeler", "Island" });
    CHECK(opts(s) == std::vector<int>{ 103 });
    CHECK(opts(HtReal(s)) == std::vector<int>{ 103 });
    // A Plains does not pay the {U}: the wall stays.
    const GameState w = HtReal(HtState(fl, { "Forest", "Forest", "Wall of Omens", "Thragtusk" }, { "Aether Channeler", "Plains" }));
    CHECK(opts(w) == std::vector<int>{ 103, 102 });
}

TEST_CASE("Hand types: Last Stand's Dryad Arbor need looks for a creature in hand")
{
    static const LastStandProvider ls;
    auto key = [&](const GameState& s) { std::uint64_t k = 0; REQUIRE(ls.LandSearchPickOrderKey(s, 0, k)); return k; };
    const GameState s = HtState(ls, { "Forest", "Forest", "Forest", "Forest", "Forest", "Forest", "Forest" },
                                { "Last Stand", "Birds of Paradise" });
    CHECK(key(HtReal(s)) == key(s));
}

TEST_CASE("Hand types: Spirits' Lingering Souls access finds the black dual in the library")
{
    static const SpiritsProvider sp;
    const GameState s = HtState(sp, { "Plains", "Island", "Plains" },
                                { "Flooded Strand", "Lingering Souls", "Supreme Phantom", "Mausoleum Wanderer", "Metallic Mimic",
                                  "Plains", "Island", "Aether Vial" }, { "Godless Shrine", "Plains" });
    CHECK(HtShed(sp, HtReal(s)) == HtShed(sp, s));
}

TEST_CASE("Hand types: Buyback sees a Forest in hand (discard keys and the Sprawl offer)")
{
    static const BuybackProvider bb;
    const GameState s = HtState(bb, { "Island" }, { "Forest", "Utopia Sprawl", "Sprout Swarm", "Semblance Anvil", "Brainstorm",
                                                    "Island", "Island", "Exploration", "Memory Crystal" });
    CHECK(HtShed(bb, HtReal(s)) == HtShed(bb, s));
    // Birds in hand, a Forest to drop and another green source: the Sprawl cast is mana-neutral, so it is offered.
    const GameState o = HtState(bb, { "Simic Growth Chamber" }, { "Birds of Paradise", "Utopia Sprawl", "Forest" });
    CHECK(bb.OffersCastNow(o, 0, HtDef("Utopia Sprawl")));
    CHECK(bb.OffersCastNow(HtReal(o), 0, HtDef("Utopia Sprawl")));
}

TEST_CASE("Hand types: the coin route counts the land drop")
{
    static const CoinFlipProvider cf;
    const GameState s = HtState(cf, { "Tavern Scoundrel", "Island", "Mountain" }, { "Frenetic Efreet", "Braingeyser", "Island" });
    CHECK(CoinRoutePiecesInPlace(s, 0));
    CHECK(CoinRoutePiecesInPlace(HtReal(s), 0));
}

TEST_CASE("Hand types: the Alchemist's Living Wish counts the Forests in hand")
{
    static const AccomplishedAlchemistProvider aa;
    GameState s = HtState(aa, { "Forest" }, { "Living Wish", "Forest" });
    for (const char* n : { "Forest", "Island" }) { s.players[0].sideboard.push_back(HtCard(n, 500)); }
    const CardParams& wish = HtDef("Living Wish").params;
    const std::vector<std::string> full = aa.TutorCandidates(s, 0, wish);
    CHECK(HtHas(full, "Island"));   // two Forests held: the one land offered is the Island
    CHECK(aa.TutorCandidates(HtReal(s), 0, wish) == full);
}

TEST_CASE("Hand types: Maze's End counts the lands in hand")
{
    static const MazesEndProvider me;
    GameState s = HtState(me, { "Maze's End", "Gond Gate", "Burgeoning" }, { "Forest", "Forest" },
                          { "Talon Gates of Madara", "Baldur's Gate", "Maze's End" });
    {
        // A spare land: Burgeoning is effective, so Talon Gates is withheld.
        const HtArm a(heurarm::MAZE_TALON_EFFECTIVE, 1);
        CHECK_FALSE(HtHas(me.TutorCandidates(HtReal(s), 0, HtDef("Sylvan Scrying").params), "Talon Gates of Madara"));
    }
    Action act;
    act.kind         = Action::Kind::ActivatePermAbility;
    act.ability_mode = Action::AbilityMode::TapTutorPut;
    act.def          = &HtDef("Maze's End");
    act.card_name    = act.def->card.m_name;
    const std::vector<Action> cands{ act };
    // A drop open and a land to play: the activation does not move to the front.
    CHECK(me.PlanMoveOrderFront(HtReal(s), cands, { 0 }, false) == me.PlanMoveOrderFront(s, cands, { 0 }, false));
    CHECK_FALSE(me.PlanMoveOrderFront(HtReal(s), cands, { 0 }, false));
}

TEST_CASE("Hand types: Blood Sun's cleanup keeps its land floor")
{
    static const BloodSunProvider bs;
    // The bucket discard is behind MTG_BLOODSUN_BUCKET_DISCARD (default OFF), so the case arms it. Every card fills a
    // keep slot: the second drop-maker (Burgeoning) goes before the three-land floor. With the lands unseen (the old
    // read) they held no slot and went first. No Dimir Machinations or Fastbond: either leaves a junk card to shed.
    const HtArm a(heurarm::BLOODSUN_BUCKET_DISCARD, 1);
    const GameState s = HtState(bs, { "Swamp" }, { "City of Brass", "Scorched Ruins", "Copperline Gorge", "Blood Sun", "Time Warp",
                                                   "Grim Tutor", "Exploration", "Burgeoning" });
    const std::vector<std::string> full = HtShed(bs, s);
    REQUIRE_FALSE(full.empty());
    CHECK(full.front() == "Burgeoning");
    CHECK(HtShed(bs, HtReal(s)) == full);
}

TEST_CASE("Hand types: Planeswalkers' dig, +3 target and discard")
{
    static const PlaneswalkersProvider pw;
    // Five lands counting the hand: no longer short, so the creature comes before the land.
    const std::vector<Card> look{ HtCard("Forest", 400), HtCard("Birds of Paradise", 401) };
    const GameState d = HtReal(HtState(pw, { "Forest", "Forest", "Forest" }, { "Island", "Island" }));
    CHECK(pw.EtbDigCandidates(d, 0, HtPlaceholders(look), { 0, 1 }) == std::vector<int>{ 1, 0 });
    // A Jace in hand needs the only Island: the +3 is aimed at the Forest alone. Loyalty 6: an own target is allowed only
    // when +3 makes the ultimate (9) payable.
    const GameState t = HtState(pw, { "Island", "Forest" }, { "Jace, the Mind Sculptor" });
    const CardDefinition& bolas = HtDef("Nicol Bolas, Planeswalker");
    CHECK(pw.OwnPermanentLoyaltyTargets(t, bolas, 0, 6, { 100, 101 }) == std::vector<int>{ 101 });
    CHECK(pw.OwnPermanentLoyaltyTargets(HtReal(t), bolas, 0, 6, { 100, 101 }) == std::vector<int>{ 101 });
    // Reflecting Pool is a source only with another land behind it, and Selesnya Sanctuary needs one to return.
    const GameState h = HtState(pw, {}, { "Reflecting Pool", "Selesnya Sanctuary", "Forest", "Oko, Thief of Crowns", "Karn Liberated",
                                          "Ral Zarek", "Garruk, Primal Hunter", "Doubling Season", "Interplanar Beacon" });
    CHECK(HtShed(pw, HtReal(h)) == HtShed(pw, h));
}

TEST_CASE("Hand types: Curses' discard keeps lands, and the projection finds the Curses left in the library")
{
    static const CursesProvider cu;
    const GameState s = HtState(cu, { "Swamp" }, { "Curse of Thirst", "Brainspoil", "Lightning Bolt", "Forest", "Mountain", "Cruel Reality",
                                                   "Wildfire", "Utopia Sprawl", "Toxic Deluge" });
    const GameState r = HtReal(s);
    std::vector<int> full = cu.CleanupDiscardShedOrder(s, nullptr), real = cu.CleanupDiscardShedOrder(r, nullptr);
    CHECK(real == full);
    REQUIRE(real.size() == 9);
    // Two lands on one in play are kept ahead of the wipes.
    auto at = [&](int i) { return std::find(real.begin(), real.end(), i) - real.begin(); };
    CHECK(at(3) > at(6));
    CHECK(at(4) > at(6));

    GameState k = HtState(cu, { "Curse of Misfortunes" }, {}, { "Cruel Reality", "Curse of Thirst", "Curse of Bloodletting" });
    k.battlefield[0].enchanted_player = 1;
    k.players[1].life = 12;
    CHECK(CursesProjectedKillUpkeep(k, 0, 6) > 0);
    CHECK(CursesProjectedKillUpkeep(HtReal(k), 0, 6) == CursesProjectedKillUpkeep(k, 0, 6));
}

TEST_CASE("Hand types: Stuffy Doll's Escape ranks a reflector in hand by its power")
{
    static const StuffyDollProvider sd;
    const GameState s = HtState(sd, { "Mogg Maniac" }, { "Boros Reckoner" });   // 1/1 in play, 3/3 in hand
    auto run = [&](const GameState& g) { std::vector<int> io{ 100, 200 }; sd.IndestructibleGrantTargetCandidates(g, HtDef("Loran's Escape"), 0, io); return io; };
    CHECK(run(s) == std::vector<int>{ 100, 200 });
    CHECK(run(HtReal(s)) == run(s));
}

TEST_CASE("Hand types: a copy token may name a creature cast first from hand")
{
    static const CipherProvider ci;
    const GameState s = HtReal(HtState(ci, {}, { "Stolen Identity", "Venomthrope", "Island" }));
    const std::vector<CopyTokenCand> c = CopyTokenCandidates(s, 0, /*include_hand=*/true, 200);
    REQUIRE(c.size() == 1);
    CHECK(c[0].number == 201);
    CHECK(c[0].in_hand);
    CHECK(c[0].card->m_name == "Venomthrope");
}

TEST_CASE("Hand types: the engine's enumeration reads hand creatures and hand spells")
{
    static const GenericProvider gp;
    // Fleshbag Marauder may sacrifice a creature cast earlier in the same plan (a negative hand pin).
    auto pins = [](const GameState& s)
    {
        int n = 0;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true)) { n += a.card_name.str() == "Fleshbag Marauder" && a.chosen_x < 0; }
        return n;
    };
    const GameState f = HtState(gp, { "Swamp", "Swamp", "Swamp", "Swamp" }, { "Fleshbag Marauder", "Blood Scrivener" });
    CHECK(pins(f) == 1);
    CHECK(pins(HtReal(f)) == 1);
    // Surge needs another SPELL cast first: a hand of lands does not enable it.
    auto surges = [](const GameState& s)
    {
        int n = 0;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true)) { n += a.surge_pending; }
        return n;
    };
    const GameState l = HtState(gp, { "Mountain", "Mountain", "Mountain", "Mountain" }, { "Fall of the Titans", "Mountain" });
    CHECK(surges(l) == 0);
    CHECK(surges(HtReal(l)) == 0);
    const GameState b = HtState(gp, { "Mountain", "Mountain", "Mountain", "Mountain" }, { "Fall of the Titans", "Lightning Bolt" });
    CHECK(surges(HtReal(b)) > 0);
}

TEST_CASE("Hand types: keep features never depended on the placeholder land flag")
{
    // ComputeKeepFeatures resolves every land through LandFaceDefOf first, so its c.IsLand() fallback needs no change.
    const KeepModel m;
    std::ifstream in(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    const nlohmann::json all = nlohmann::json::parse(in);
    int cards = 0;
    for (const auto& j : all.at("cards"))
    {
        const std::vector<Card> full{ HtCard("Mountain", 1), HtCard(j.at("name").get<std::string>(), 2), HtCard("Lightning Bolt", 3) };
        CHECK(ComputeKeepFeatures(HtPlaceholders(full), 0, true, m) == ComputeKeepFeatures(full, 0, true, m));
        ++cards;
    }
    CHECK(cards > 1000);
}
