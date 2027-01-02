// The USER's keep orders for Flicker, Firebreathing and Cipher (src/ai/DiscardKeepLines.cpp; specs
// docs/design/discard-bucket-drafts-*.md). All six flags are DEFAULT ON.
//
// Every expectation is derived by hand from the draft. Each position is checked with name-only hand cards, as a real
// game holds them, AND with full cards, and with the hand reversed: the three must agree.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/MulliganProfileIO.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
using Names = std::vector<std::string>;

const CardDefinition& KlDef(const std::string& name)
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

GameState KlState(const Names& hand, const Names& board, const Names& opp, int opp_life, bool full)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = opp_life;
    int num = 1;
    for (const std::string& n : hand)
    {
        Card c;
        if (full) { c = KlDef(n).card; }
        else      { KlDef(n); c.m_name = n; c.RehashName(); }
        c.m_number = num++;
        s.players[0].hand.push_back(c);
    }
    for (int side = 0; side < 2; ++side)
    {
        for (const std::string& n : side == 0 ? board : opp)
        {
            Permanent p;
            p.card              = KlDef(n).card;
            p.card.m_number     = num++;
            p.controller_index  = p.owner_index = side;
            p.entered_this_turn = false;
            s.battlefield.push_back(p);
        }
    }
    return s;
}

// The whole shed order by name, first to go first; placeholder, full and reversed hands must agree.
template <class Provider>
Names Shed(Names hand, const Names& board = {}, const Names& opp = {}, int opp_life = 20)
{
    auto one = [&](bool full)
    {
        const GameState s = KlState(hand, board, opp, opp_life, full);
        Names out;
        for (int i : Provider::BucketShedOrder(s)) { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
        return out;
    };
    const Names got = one(false);
    CHECK(got.size() == hand.size());
    CHECK(one(true) == got);
    std::reverse(hand.begin(), hand.end());
    CHECK(one(false) == got);
    return got;
}
const auto Flick = [](Names h, const Names& b = {}, const Names& o = {}) { return Shed<FlickerProvider>(std::move(h), b, o); };

struct KlArms
{
    KlArms(std::initializer_list<heurarm::Slot> on, std::initializer_list<heurarm::Slot> off = {})
    { for (heurarm::Slot x : on) { heurarm::t_arm[x] = 1; } for (heurarm::Slot x : off) { heurarm::t_arm[x] = 0; } }
    ~KlArms() { heurarm::Clear(); }
};

struct KlDeck
{
    const char* deck; const char* prof;
    heurarm::Slot discard, bottom;
};
const KlDeck kFlick{ "decks/Flicker/Flicker.cod", "decks/Flicker/Flicker.profile.json",
                     heurarm::FLICKER_BUCKET_DISCARD, heurarm::FLICKER_BUCKET_BOTTOM };
const KlDeck kFire{ "decks/Firebreathing/Firebreathing.cod", "decks/Firebreathing/Firebreathing.profile.json",
                    heurarm::FIREBREATHING_BUCKET_DISCARD, heurarm::FIREBREATHING_BUCKET_BOTTOM };
const auto Fire = [](Names h, const Names& b = {}) { return Shed<FirebreathingProvider>(std::move(h), b); };

const KlDeck kCiph{ "decks/Cipher/Cipher.cod", "decks/Cipher/Cipher.profile.json",
                    heurarm::CIPHER_BUCKET_DISCARD, heurarm::CIPHER_BUCKET_BOTTOM };
const auto Ciph = [](Names h, const Names& b = {}, const Names& o = {}) { return Shed<CipherProvider>(std::move(h), b, o); };

// Recursion has a BOTTOM order only; its cleanup discard is another rule (one flag, so both slots name it).
struct RecBottom { static std::vector<int> BucketShedOrder(const GameState& s) { return RecursionProvider::BottomShedOrder(s); } };
const KlDeck kRec{ "decks/Recursion/Recursion.cod", "decks/Recursion/Recursion.profile.json",
                   heurarm::RECURSION_BUCKET_BOTTOM, heurarm::RECURSION_BUCKET_BOTTOM };
const auto RecBot = [](Names h) { return Shed<RecBottom>(std::move(h)); };

// A game set up from the real decklist with exactly this opening hand.
GameState KlOpening(const KlDeck& kd, const Names& hand)
{
    KlDef("Forest");
    GameState s = GoldFishRunner::SetupGame(DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kd.deck)), 77);
    Player& ap = s.ActivePlayer();
    ap.hand.clear();
    for (const std::string& n : hand)
    {
        auto it = std::find_if(ap.library.begin(), ap.library.end(), [&](const Card& c) { return c.m_name == n; });
        REQUIRE_MESSAGE(it != ap.library.end(), n);
        ap.hand.push_back(*it);
        ap.library.erase(it);
    }
    return s;
}

Names KlBottom(const KlDeck& kd, GameState s, int n, int& trials)
{
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kd.prof));
    const std::vector<Card> hand(s.ActivePlayer().hand.begin(), s.ActivePlayer().hand.end());
    AIEngine eng(prof, 1, 1);
    trials = 0;
    eng.SetBottomTrialObserver([&](const GameState&) { ++trials; });
    eng.TestBottomCards(s, n, 8);
    Names out;
    for (int num : eng.LastBottomedNumbers())
    { for (const Card& c : hand) { if (c.m_number == num) { out.push_back(c.m_name.str()); } } }
    return out;
}

// The draft's worked hands through the real bottoming route: no trial games, and these bottoms in this order.
void CheckWorked(const KlDeck& kd, const Names& hand, const Names& bottom2)
{
    const GameState s = KlOpening(kd, hand);
    const KlArms arms{ kd.discard, kd.bottom };
    REQUIRE(ResolveProvider(s).ShipsBucketBottoming(s));
    int trials = 0;
    CHECK(KlBottom(kd, s, 1, trials) == Names{ bottom2[0] });
    CHECK(trials == 0);
    CHECK(KlBottom(kd, s, 2, trials) == bottom2);
    CHECK(trials == 0);
}

const KlDeck kCoin{ "decks/Coin Flip/Coin Flip.cod", "decks/Coin Flip/Coin Flip.profile.json",
                    heurarm::COIN_BUCKETS_V2, heurarm::COIN_BUCKET_BOTTOM };
const KlDeck kSunD{ "decks/Blood Sun/Blood Sun.cod", "decks/Blood Sun/Blood Sun.profile.json",
                    heurarm::BLOODSUN_BUCKET_DISCARD, heurarm::BLOODSUN_BUCKET_BOTTOM };
const auto Sun = [](Names h, const Names& b = {}) { return Shed<BloodSunProvider>(std::move(h), b); };
const auto Coin = [](Names h, const Names& b = {}, const Names& o = {}) { return Shed<CoinFlipProvider>(std::move(h), b, o); };
const std::string Thumb = "Krark's Thumb", Stitch = "Stitch in Time", Krark = "Krark, the Thumbless", Gamb = "Gamble";
const std::string Fiery = "Fiery Gambit", Chance = "Chance Encounter", Mtn = "Mountain", Bluffs = "Cascade Bluffs";
const std::string Falls = "Sulfur Falls", Vents = "Steam Vents", Orch = "Forbidden Orchard", Tav = "Tavern Scoundrel";
const std::string Efr = "Frenetic Efreet", Mud = "Muddle the Mixture", Gey = "Braingeyser", Rec = "Imperial Recruiter";
const std::string Reef = "Shivan Reef", Yus = "Yusri, Fortune's Flame";

const std::string TG = "Temple Garden", OT = "Overgrown Tomb", BP = "Breeding Pool", KV = "Krosan Verge";
const std::string WH = "Windswept Heath", VC = "Verdant Catacombs", MR = "Misty Rainforest", AC = "Azorius Chancery";
const std::string F = "Forest", P = "Plains", S = "Swamp", I = "Island";
const std::string Wake = "Mirari's Wake", Debt = "Debt to the Deathless", Wurm = "Panglacial Wurm", Cult = "Cultivate";
const std::string Reach = "Kodama's Reach", Expl = "Exploration", Burg = "Burgeoning", Fare = "Farewell";
const std::string Birds = "Birds of Paradise", Herder = "Soulherder", Circle = "Teleportation Circle";
const std::string Thassa = "Thassa, Deep-Dwelling", Venser = "Venser, the Sojourner", Pan = "Panharmonicon";
const std::string Omens = "Wall of Omens", Bloss = "Wall of Blossoms", Mage = "Reflector Mage", Slime = "Acidic Slime";
const std::string Chan = "Aether Channeler", Tusk = "Thragtusk";
const std::string Mt = "Snow-Covered Mountain", Myr = "Myriad Landscape", Baub = "Wayfarer's Bauble", Lens = "Extraplanar Lens";
const std::string Braid = "Braid of Fire", Molt = "Moltensteel Dragon", Stalk = "Skyship Stalker", Titan = "Inferno Titan";
const std::string Star = "Inferno of the Star Mounts", Akr = "Akroma, Angel of Fury", Rage = "Temur Battle Rage";
const std::string Bolt = "Lightning Bolt", Storm = "Comet Storm", Pyro = "Pyroclasm";
const std::string Cham = "Simic Growth Chamber", Sanc = "Botanical Sanctum", Tarn = "Scalding Tarn", WG = "Wild Growth";
const std::string Inv = "Invisible Stalker", Ledge = "Silhana Ledgewalker", HS = "Hidden Strings", LT = "Last Thoughts";
const std::string SI = "Stolen Identity", HB = "Hands of Binding", Tower = "Sentinel Tower", Aeth = "Aetherflux Reservoir";
const std::string Pond = "Ponder";
}   // namespace

TEST_CASE("Keep lines: the shed order lists every mainboard card exactly once")
{
    for (const auto& [kd, names] : { std::pair<KlDeck, Names>{ kFlick, FlickerProvider::BucketShedNames() },
                                    std::pair<KlDeck, Names>{ kFire, FirebreathingProvider::BucketShedNames() },
                                    std::pair<KlDeck, Names>{ kCiph, CipherProvider::BucketShedNames() },
                                    std::pair<KlDeck, Names>{ kCoin, CoinFlipProvider::BucketShedNames() },
                                    std::pair<KlDeck, Names>{ kSunD, BloodSunProvider::BucketShedNames() },
                                    std::pair<KlDeck, Names>{ kRec, RecursionProvider::BottomShedNames() } })
    {
        std::set<std::string> deck;
        for (const Card& c : DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kd.deck)).mainboard) { deck.insert(c.m_name.str()); }
        const std::set<std::string> listed(names.begin(), names.end());
        CHECK(listed.size() == names.size());
        CHECK(listed == deck);
    }
}

TEST_CASE("Keep lines: both flags are ON by default, and off is the generic rule with trial-game bottoming")
{
    for (const KlDeck& kd : { kFlick })
    {
        const GameState s = KlOpening(kd, Names{ I, P, Birds, Herder, Pan, Omens, Bloss });
        const DecisionProvider& prov = ResolveProvider(s);
        const std::vector<int> generic = GenericProvider().CleanupDiscardCandidates(s, nullptr);
        int trials = 0;
        CHECK(prov.HasCleanupDiscardPolicy(s));
        CHECK(prov.ShipsBucketBottoming(s));
        KlBottom(kd, s, 1, trials);
        CHECK(trials == 0);
        { const KlArms none({}, { kd.discard, kd.bottom });
          CHECK_FALSE(prov.HasCleanupDiscardPolicy(s));
          CHECK_FALSE(prov.ShipsBucketBottoming(s));
          CHECK(prov.CleanupDiscardCandidates(s, nullptr) == generic);
          KlBottom(kd, s, 1, trials);
          CHECK(trials > 0); }
        { const KlArms bottom_only({ kd.bottom }, { kd.discard });       // no policy, no bottoming by it
          CHECK_FALSE(prov.ShipsBucketBottoming(s));
          CHECK(prov.CleanupDiscardCandidates(s, nullptr) == generic); }
        { const KlArms discard_only({ kd.discard }, { kd.bottom });     // the cleanup follows the policy, bottoms stay trial games
          CHECK(prov.HasCleanupDiscardPolicy(s));
          CHECK_FALSE(prov.ShipsBucketBottoming(s));
          const std::vector<int> cand = prov.CleanupDiscardCandidates(s, nullptr);
          REQUIRE(cand.size() == 1);
          const std::string shed = s.ActivePlayer().hand[static_cast<std::size_t>(cand[0])].m_name.str();
          CHECK(shed == Pan);
          KlBottom(kd, s, 1, trials);
          CHECK(trials > 0); }
    }
}

TEST_CASE("Keep lines: the draft's worked hands")
{
    CheckWorked(kFlick, { I, P, Birds, Herder, Pan, Omens, Bloss }, { Pan, Omens });
    CheckWorked(kFlick, { MR, WH, P, Birds, Bloss, Circle, Venser }, { Venser, P });
    CheckWorked(kFlick, { TG, BP, F, AC, Tusk, Mage, Slime }, { Slime, F });
}

TEST_CASE("Flicker keep lines: lands")
{
    CHECK(Flick({ AC, F, P }) == Names{ AC, P, F });              // Chancery waits for the third land
    CHECK(Flick({ AC, F }) == Names{ AC, F });                    // unless nothing else is left
    CHECK(Flick({ P, I }, { F }) == Names{ I, P });               // white before blue
    CHECK(Flick({ F, Pan }, { TG, BP, F, P, I }) == Names{ F, Pan });   // five in play: surplus
}
TEST_CASE("Flicker keep lines: Birds")
{
    CHECK(Flick({ TG, BP, Birds, Birds, Pan }) == Names{ Pan, Birds, Birds, BP, TG });
    CHECK(Flick({ P, I, Birds, Circle }) == Names{ Circle, Birds, I, P });   // no green, no third land: still the third mana
    // State rule: with five mana in play Birds goes right after the surplus lands.
    CHECK(Flick({ Birds, Pan, Pan, I, Herder }, { TG, BP, F, F }) == Names{ Pan, Birds, I, Pan, Herder });   // the fifth mana is a land first
    CHECK(Flick({ Birds, Pan, Pan, I, Herder }, { TG, BP, F, F, P }) == Names{ I, Birds, Pan, Pan, Herder });
    CHECK(Flick({ Birds, Pan, Pan, I, Herder }, { TG, BP, F, F, Birds }) == Names{ I, Birds, Pan, Pan, Herder });   // mana, not lands
}
TEST_CASE("Flicker keep lines: blinkers, net of the board")
{
    CHECK(Flick({ Venser, Circle, Thassa, Herder }) == Names{ Venser, Circle, Thassa, Herder });
    CHECK(Flick({ Circle, Thassa, Tusk }, { TG, Herder }) == Names{ Circle, Thassa, Tusk });
    CHECK(Flick({ Herder, Pan }, { Circle, Venser, Pan }) == Names{ Pan, Herder });
}
TEST_CASE("Flicker keep lines: creatures with an enter effect")
{
    CHECK(Flick({ TG, BP, Omens, Chan }) == Names{ Chan, Omens, BP, TG });        // two lands: a castable Wall first
    CHECK(Flick({ TG, BP, F, Omens, Chan }) == Names{ Chan, Omens, F, BP, TG });  // the two-mana Wall at any land count
    CHECK(Flick({ F, F, Omens, Chan }) == Names{ Chan, Omens, F, F });            // neither castable: the cheaper
    CHECK(Flick({ Tusk, Slime }) == Names{ Slime, Tusk });                        // nothing at three mana or less
    CHECK(Flick({ F, F, F, Mage, Bloss, Tusk }) == Names{ Mage, Tusk, Bloss, F, F, F });   // second: closest to castable
    CHECK(Flick({ Tusk, Pan }, { Bloss, Omens }) == Names{ Tusk, Pan });          // both lines filled by the board
}
TEST_CASE("Flicker: the USER's order, 2027-01-01")
{
    // Nothing costs five: the second blinker goes ahead of the fifth mana.
    CHECK(Flick({ TG, BP, F, P, Birds, Bloss, Herder, Mage, Pan, Thassa })
          == Names{ F, Thassa, Pan, Mage, P, Herder, Bloss, Birds, BP, TG });
    // A five-drop in hand: the fifth mana first, then the second blinker, then the third creature.
    CHECK(Flick({ TG, BP, F, P, Birds, Bloss, Herder, Mage, Pan, Thassa, Tusk })
          == Names{ Mage, Thassa, F, Pan, Tusk, P, Herder, Bloss, Birds, BP, TG });
    // Four mana with no blue: the Island holds the first bucket open, over everything but not the spare Forest.
    CHECK(Flick({ I, F, Pan, Herder }, { F, F, TG, P }) == Names{ F, Pan, Herder, I });
    CHECK(Flick({ Birds, Pan, Herder }, { F, F, TG, P, F }) == Names{ Pan, Herder, Birds });   // no land for it: a Birds
    CHECK(Flick({ I, F, Pan, Herder }, { F, F, TG, P, Birds }) == Names{ I, F, Pan, Herder });   // Birds covers blue
    // Chancery is two mana: with two lands it reaches four, so the Forest is only the fifth.
    CHECK(Flick({ TG, BP, F, AC, Pan }) == Names{ F, Pan, AC, BP, TG });
}
TEST_CASE("Flicker: a colour is missing while some creature in the deck cannot have its coloured cost paid")
{
    const std::string Spara = "Spara's Headquarters";
    CHECK(Flick({ F, I, Pan, Herder }, { TG, I, P }) == Names{ I, Pan, Herder, F });       // one green source: Acidic Slime needs two
    CHECK(Flick({ I, F, Pan, Herder }, { F, F, Spara }) == Names{ F, Pan, Herder, I });    // one land cannot make white and blue at once
    CHECK(Flick({ I, F, Pan, Herder }, { F, F, AC }) == Names{ F, I, Pan, Herder });       // Chancery makes both: nothing missing
    const KlArms off({}, { heurarm::FLICKER_COLOUR_CAST });
    CHECK(Flick({ F, I, Pan, Herder }, { TG, I, P }) == Names{ I, Pan, F, Herder });
}
TEST_CASE("Flicker: a second Birds goes after a fourth land, before a fifth one and after every piece")
{
    CHECK(Flick({ TG, BP, F, P, I, Birds, Birds, Herder, Bloss })
          == Names{ F, Birds, I, P, Herder, Bloss, Birds, BP, TG });              // the fifth land, then the second Birds
    CHECK(Flick({ TG, BP, F, P, Birds, Birds, Herder, Bloss, Thassa, Circle })
          == Names{ Birds, Circle, F, Thassa, P, Herder, Bloss, Birds, BP, TG });  // a spare piece outlasts it
    CHECK(Flick({ P, Birds, Herder, Bloss }, { TG, BP, Birds })
          == Names{ Birds, P, Herder, Bloss });                                   // one Birds in play counts as the first
    // USER: "we do keep multiple birds if we are missing mana slots as well, though. 1 land and 3 birds is a potential keep."
    CHECK(Flick({ TG, Birds, Birds, Birds, Herder, Bloss, Pan })
          == Names{ Pan, Birds, Herder, Bloss, Birds, Birds, TG });               // each Birds fills a mana slot
    CHECK(Flick({ TG, Birds, Birds, Birds, Herder, Thassa, Pan, Pan })
          == Names{ Pan, Thassa, Pan, Birds, Herder, Birds, Birds, TG });
}

TEST_CASE("Flicker state rule: lock in reach")
{
    const Names hand{ Slime, Mage, Tusk, Chan }, board{ TG, BP, F, P, Herder };
    const Names base{ Mage, Slime, Tusk, Chan };
    CHECK(Flick(hand, board) == base);
    CHECK(Flick(hand, board, { F, F }) == Names{ Mage, Tusk, Chan, Slime });
    CHECK(Flick(hand, board, { F, Bloss }) == Names{ Tusk, Chan, Mage, Slime });
    CHECK(Flick(hand, board, { F, Bloss, Bloss }) == Names{ Mage, Tusk, Chan, Slime });
    CHECK(Flick(hand, board, { F, F, F, Bloss }) == base);
    CHECK(Flick(hand, { TG, BP, F, P }, { F, F }) == base);   // no blinker out
}

TEST_CASE("Firebreathing: the USER's own bottoms in the saved references, with no trial games")
{
    CheckWorked(kFire, { Mt, Baub, Pyro, Mt, Titan, Mt, Myr }, { Pyro, Baub });     // s9: bottomed these two
    CheckWorked(kFire, { Bolt, Akr, Mt, Mt, Mt, Mt, Baub }, { Bolt, Mt });          // s10: bottomed the Bolt
    CheckWorked(kFire, { Stalk, Myr, Mt, Bolt, Bolt, Lens, Myr }, { Bolt, Bolt });  // s2: bottomed a Bolt
    const Names s8 = Fire({ Mt, Bolt, Mt, Titan, Stalk, Mt, Bolt });                // s8: two Bolts and the Titan
    CHECK(Names(s8.begin(), s8.begin() + 3) == Names{ Bolt, Bolt, Titan });
}

TEST_CASE("Firebreathing: mana sources are one bucket, split two lands and a ramp, then three and two")
{
    // Last kept first: Storm, second threat, Bolt, the sixth source, Rage, sources to five, a threat, sources to three.
    CHECK(Fire({ Mt, Mt, Mt, Mt, Mt, Myr, Baub, Lens, Molt, Titan, Rage, Bolt, Storm, Pyro })
          == Names{ Pyro, Mt, Baub, Storm, Titan, Bolt, Mt, Rage, Lens, Mt, Molt, Myr, Mt, Mt });
    CHECK(Fire({ Mt, Mt, Mt, Mt, Mt, Titan }) == Names{ Mt, Mt, Titan, Mt, Mt, Mt });         // no ramp: lands fill it
    CHECK(Fire({ Mt, Baub, Lens, Braid, Titan }) == Names{ Braid, Titan, Lens, Baub, Mt });    // one land: ramp fills it
    CHECK(Fire({ Rage, Bolt, Mt }) == Names{ Rage, Bolt, Mt });                               // no creature: no Rage line
    CHECK(Fire({ Rage, Titan, Mt, Mt, Bolt }, { Mt, Mt, Mt, Myr, Baub, Stalk })
          == Names{ Mt, Titan, Bolt, Mt, Rage });                                             // the board fills its lines
}

TEST_CASE("Firebreathing: the ramp is a combination; a second Myriad Landscape or Extraplanar Lens is a spare")
{
    CHECK(Fire({ Mt, Mt, Mt, Mt, Myr, Myr, Titan }) == Names{ Myr, Mt, Mt, Titan, Myr, Mt, Mt });             // a land before the spare
    CHECK(Fire({ Mt, Mt, Mt, Mt, Lens, Lens, Myr, Titan }) == Names{ Lens, Mt, Lens, Mt, Titan, Myr, Mt, Mt });
    CHECK(Fire({ Mt, Mt, Mt, Baub, Baub, Lens, Titan }) == Names{ Baub, Lens, Mt, Titan, Baub, Mt, Mt });     // Bauble is fine twice
    CHECK(Fire({ Mt, Myr, Myr, Lens, Lens, Titan }) == Names{ Lens, Myr, Titan, Lens, Myr, Mt });             // nothing else: spares count
    CHECK(Fire({ Baub, Lens }, { Mt, Mt, Mt, Mt, Mt }) == Names{ Baub, Lens });                               // many Mountains: the Lens
    CHECK(Fire({ Baub, Lens, Titan }, { Mt, Mt, Mt, Mt, Mt, Mt }) == Names{ Baub, Lens, Titan });
    CHECK(Fire({ Baub, Lens }, { Mt, Mt, Mt, Braid, Braid }) == Names{ Lens, Baub });                         // few: the Bauble
    CHECK(Fire({ Mt, Lens, Myr }, { Mt, Mt, Mt, Mt, Mt, Lens }) == Names{ Lens, Mt, Myr });                   // the board's copy counts
}

TEST_CASE("Cipher: the USER's own bottoms in the saved references, with no trial games")
{
    CheckWorked(kCiph, { I, Cham, WG, Ledge, Ledge, LT, Pond }, { Ledge, Pond });   // s1: bottomed these two
    CheckWorked(kCiph, { I, BP, Ledge, Ledge, HB, Tower, Aeth }, { Aeth, Ledge });  // s2: bottomed the Reservoir
    CheckWorked(kCiph, { MR, Tarn, WG, Inv, LT, Tower, Aeth }, { Aeth, Tower });    // s3: bottomed the Reservoir
}

TEST_CASE("Cipher: regular lands and Wild Growth first; the bounceland beside a Wild Growth goes last")
{
    CHECK(Ciph({ BP, BP, BP, WG, Cham }) == Names{ Cham, BP, WG, BP, BP });                 // four mana without it, then it fits
    CHECK(Ciph({ BP, WG, Cham, Inv }) == Names{ Inv, Cham, WG, BP });                       // no alternative for three mana
    CHECK(Ciph({ BP, WG, WG, Cham, Inv, Ledge, LT }) == Names{ Cham, Ledge, LT, Inv, WG, WG, BP });       // one regular land: not past three
    CHECK(Ciph({ BP, WG, WG, Cham, Inv, Ledge, HS }) == Names{ Ledge, Cham, HS, Inv, WG, WG, BP });       // Hidden Strings: kept for four
    CHECK(Ciph({ BP, BP, WG, Cham, Inv, Ledge, LT }) == Names{ Ledge, Cham, LT, Inv, WG, BP, BP });       // a second regular land: kept for four
    CHECK(Ciph({ BP, BP, Cham, Inv }) == Names{ Inv, Cham, BP, BP });                       // no Wild Growth: fine to keep
    CHECK(Ciph({ Cham, Inv }) == Names{ Cham, Inv });                                       // never the only land
}

TEST_CASE("Cipher: Hidden Strings without a Wild Growth puts the bounceland above a third regular land")
{
    const Names six{ BP, BP, BP, BP, BP, BP };
    CHECK(Ciph({ BP, BP, BP, Cham, Inv, HS }) == Names{ BP, HS, Inv, Cham, BP, BP });
    CHECK(Ciph({ BP, BP, BP, Cham, Inv, LT }) == Names{ Cham, LT, Inv, BP, BP, BP });
    CHECK(Ciph({ Cham, MR, HS }, six) == Names{ MR, Cham, HS });                            // a spare one too
    CHECK(Ciph({ Cham, MR, LT }, six) == Names{ Cham, MR, LT });
    CHECK(Ciph({ Cham, MR, HS }, { BP, BP, BP, BP, BP, BP, WG }) == Names{ Cham, MR, HS }); // not beside a Wild Growth
}

TEST_CASE("Cipher: the first cipher spell, Hands of Binding's target, and Stolen Identity at six mana")
{
    const Names three{ BP, BP, BP };
    CHECK(Ciph({ HB, Tower, Inv }, three) == Names{ HB, Tower, Inv });                      // nothing to target: after the Tower
    CHECK(Ciph({ HB, Tower, Inv }, three, { Bloss }) == Names{ Tower, HB, Inv });
    CHECK(Ciph({ LT, Tower, Inv }, three) == Names{ Tower, LT, Inv });
    CHECK(Ciph({ SI, LT, Inv }, three) == Names{ SI, LT, Inv });
    CHECK(Ciph({ SI, LT, Inv }, { BP, BP, BP, BP, Cham }) == Names{ LT, SI, Inv });         // six mana
    CHECK(Ciph({ SI, LT, HS, Inv }, { BP, BP, BP, BP, Cham }) == Names{ LT, SI, HS, Inv }); // still behind Hidden Strings
}

TEST_CASE("Cipher: a Ponder takes the place of a missing piece; with two, one is the third mana")
{
    CHECK(Ciph({ BP, BP, BP, BP, Pond, Inv, LT, Tower }) == Names{ Tower, BP, Pond, LT, Inv, BP, BP, BP });   // nothing missing
    CHECK(Ciph({ BP, BP, BP, Pond, LT, Tower }) == Names{ Tower, LT, Pond, BP, BP, BP });       // the creature's place
    CHECK(Ciph({ BP, BP, Pond, Inv, LT, Tower }) == Names{ Tower, LT, Inv, Pond, BP, BP });     // the third mana's
    CHECK(Ciph({ BP, BP, BP, Pond, Pond, LT, Tower }) == Names{ Tower, BP, LT, Pond, Pond, BP, BP });   // the third land becomes the fourth mana
    CHECK(Ciph({ BP, BP, BP, Pond, Pond, Tower }) == Names{ Tower, BP, Pond, Pond, BP, BP });
}

// Bottoming is judged as a set: the USER's picks in any order.
void CheckCoinRef(const Names& hand, const Names& bottomed)
{
    const GameState s = KlOpening(kCoin, hand);
    const KlArms arms{ kCoin.discard, kCoin.bottom };
    int trials = 0;
    Names got = KlBottom(kCoin, s, static_cast<int>(bottomed.size()), trials), want = bottomed;
    std::sort(got.begin(), got.end());
    std::sort(want.begin(), want.end());
    CHECK(got == want);
    CHECK(trials == 0);
}

TEST_CASE("Coin Flip V2: the USER's own eight bottoms in the saved references, with no trial games")
{
    CheckCoinRef({ Gamb, Mtn, Gey, Mtn, Mud, Efr, Falls }, { Gamb, Mtn });            // s10
    CheckCoinRef({ Thumb, Gamb, Chance, Chance, Falls, Efr, I }, { Thumb });          // s1
    CheckCoinRef({ Tav, Gey, Stitch, Fiery, Bluffs, Fiery, Falls }, { Fiery, Fiery, Stitch });   // s2
    CheckCoinRef({ Gey, Chance, Orch, Reef, Gey, Falls, Tav }, { Chance });           // s3
    CheckCoinRef({ Thumb, Thumb, Stitch, Falls, Vents, Gamb, Tav }, { Thumb });       // s4
    CheckCoinRef({ I, I, Mud, Mud, Orch, Tav, Rec }, { Mud });                        // s6
    CheckCoinRef({ Tav, Stitch, Gey, Mud, Falls, Mtn, Fiery }, { Mud, Fiery });       // s7
    CheckCoinRef({ Thumb, Efr, Mtn, Mtn, Thumb, I, Chance }, { Thumb });              // s8
}

TEST_CASE("Coin Flip V2: default ON for discards and bottoms; each flag off restores what it replaced")
{
    const GameState s = KlOpening(kCoin, { Mtn, Mtn, Mtn, Mtn, I, Gey, Tav });
    const CoinFlipProvider prov;
    CHECK(CoinFlipProvider::BucketsV2On());
    CHECK(prov.CleanupDiscardShedOrder(s, nullptr) == CoinFlipProvider::BucketShedOrder(s));
    CHECK(prov.ShipsBucketBottoming(s));
    int trials = 0;
    KlBottom(kCoin, s, 1, trials);
    CHECK(trials == 0);
    { const KlArms off({}, { kCoin.bottom });
      CHECK_FALSE(prov.ShipsBucketBottoming(s));
      KlBottom(kCoin, s, 1, trials);
      CHECK(trials > 0); }
    { const KlArms off({}, { kCoin.discard });
      CHECK(prov.CleanupDiscardShedStable());
      CHECK(prov.CleanupDiscardShedOrder(s, nullptr) == prov.CoinCleanupRanking(s));
      CHECK_FALSE(prov.ShipsBucketBottoming(s)); }
}

TEST_CASE("Coin Flip V2: lands by colour, never by hand position")
{
    CHECK(Coin({ Mtn, Mtn, Mtn, I, Gey })[0] == Mtn);
    CHECK(Coin({ Gey, Mud, Tav, Mtn, Mtn, I, Stitch, Krark }, { Mtn, Mtn })[0] == Mtn);   // the draft's example 1: not the only Island
    CHECK(Coin({ Bluffs, Mtn }) == Names{ Bluffs, Mtn });                     // Bluffs alone makes only {C}
}

TEST_CASE("Coin Flip V2: a card that finds a missing piece takes that piece's own line")
{
    const Names base{ Gey, Tav, Efr, Mtn, I, Vents, Stitch };
    const Names shed = Coin(base);
    const auto swapped = [&](const std::string& piece, const std::string& finder)
    {
        Names h = base, want = shed;
        std::replace(h.begin(), h.end(), piece, finder);
        std::replace(want.begin(), want.end(), piece, finder);
        CHECK(Coin(h) == want);                                               // nothing else moves
    };
    swapped(Gey, Mud);  swapped(Gey, Gamb);
    swapped(Tav, Mud);  swapped(Tav, Rec);  swapped(Tav, Gamb);
    swapped(Efr, Rec);  swapped(Efr, Gamb);
    CHECK(Coin({ Gey, Tav, Efr, Mtn, I, Vents, Mud })[0] == Mud);             // nothing missing: a spare
}

TEST_CASE("Coin Flip V2: Krark's Thumb follows its partner; permanents of ours fill their lines")
{
    CHECK(Coin({ Thumb, Yus, Stitch }) == Names{ Thumb, Yus, Stitch });
    CHECK(Coin({ Krark, Yus, Thumb })[0] == Krark);                           // Yusri right after Stitch
    CHECK(Coin({ Thumb, Gamb, Gamb, Gamb, Gamb })[0] == Thumb);               // no partner: first to go
    CHECK(Coin({ Thumb, Stitch }, { Thumb })[0] == Thumb);
    CHECK(Coin({ Efr, Stitch }, { Efr }) == Names{ Efr, Stitch });
    CHECK(Coin({ Tav, Stitch }, { Tav }) == Names{ Tav, Stitch });
    CHECK(Coin({ Fiery, Gey, Gey }) == Names{ Fiery, Gey, Gey });             // no target: a spare
    CHECK(Coin({ Fiery, Gey, Gey }, {}, { Tav }) == Names{ Gey, Fiery, Gey });
}

// Blood Sun, the USER's B14 buckets (docs/design/analysis-Blood Sun.md).
const std::string BSun = "Blood Sun", Revel = "Diabolic Revelation", Warp = "Time Warp", Grim = "Grim Tutor";
const std::string Mach = "Dimir Machinations", Fast = "Fastbond", City = "City of Brass", Marsh = "Blooming Marsh";
const std::string Gorge = "Copperline Gorge", Cairns = "Graven Cairns", Tomb = "Overgrown Tomb";
const std::string LField = "Lotus Field", LVale = "Lotus Vale", Ruins = "Scorched Ruins";

TEST_CASE("Blood Sun buckets: default ON for discards and bottoms, with no trial games")
{
    const GameState s = KlOpening(kSunD, { BSun, Revel, Warp, Expl, City, Marsh, Ruins });
    const DecisionProvider& prov = ResolveProvider(s);
    CHECK(prov.HasCleanupDiscardPolicy(s));
    CHECK(prov.ShipsBucketBottoming(s));
    int trials = 0;
    CHECK(KlBottom(kSunD, s, 1, trials) == Names{ Ruins });
    CHECK(trials == 0);
    { const KlArms off({}, { kSunD.bottom });
      CHECK_FALSE(prov.ShipsBucketBottoming(s));
      KlBottom(kSunD, s, 1, trials);
      CHECK(trials > 0); }
}

TEST_CASE("Blood Sun buckets: the only red source stays for Blood Sun, and the black ones for a Grim Tutor")
{
    const Names a = Sun({ BSun, Tomb, Marsh, Gorge, Tomb });
    CHECK(a[0] == Tomb);
    CHECK(a[3] == Gorge);                                                    // the last land to go; Blood Sun after it
    CHECK(a[4] == BSun);
    CHECK(Sun({ Gorge, Gorge, Gorge, Marsh, Tomb })[0] == Gorge);             // one red source is enough; two make black
}

TEST_CASE("Blood Sun buckets: one Blood Sun, or a tutor in its place; a spare copy goes first")
{
    CHECK(Sun({ BSun, BSun, Ruins, Burg, Revel })[0] == BSun);
    CHECK(Sun({ BSun, Revel, Burg }, { BSun })[0] == BSun);
    CHECK(Sun({ Grim, Mach, City, Revel }).back() == Grim);                  // the tutor stands in for the missing Blood Sun
    CHECK(Sun({ Grim, Mach, City, Revel })[0] == Mach);
}

TEST_CASE("Blood Sun buckets: two land-drop cards counting the field, none with Fastbond")
{
    CHECK(Sun({ Expl, Burg, Revel })[0] == Burg);
    CHECK(Sun({ Burg, Fast, Revel, Warp })[0] == Burg);
    CHECK(Sun({ Expl, Ruins, Revel, City }, { Fast })[0] == Expl);
}

TEST_CASE("Blood Sun buckets: with Blood Sun out and the colours covered, 3-4 mana lands come before ordinary ones")
{
    CHECK(Sun({ Marsh, City, LVale, Ruins }, { BSun, LField })[0] == Marsh);
    CHECK(Sun({ Marsh, City, LVale, Ruins }, { BSun, LField })[1] == City);
}

// Modern Auras, the USER's buckets of 2026-12-12: one attacker, three lands, three Auras; Path to Exile is a spare.
TEST_CASE("Modern Auras: its buckets choose the bottoms by default, with no trial games")
{
    const KlDeck kAura{ "decks/Modern Auras/Modern Auras.cod", "decks/Modern Auras/Modern Auras.profile.json",
                        heurarm::Slot{}, heurarm::MODERN_AURAS_BUCKET_BOTTOM };
    const GameState s = KlOpening(kAura, { "Path to Exile", "Slippery Bogle", TG, F, "Rancor", "Ethereal Armor", "Silhana Ledgewalker" });
    CHECK(ResolveProvider(s).ShipsBucketBottoming(s));
    int trials = 0;
    CHECK(KlBottom(kAura, s, 2, trials) == Names{ "Path to Exile", "Silhana Ledgewalker" });
    CHECK(trials == 0);
    { const KlArms off({}, { kAura.bottom });
      CHECK_FALSE(ResolveProvider(s).ShipsBucketBottoming(s));
      KlBottom(kAura, s, 1, trials);
      CHECK(trials > 0); }
}

// ---- Recursion: the London bottom by three buckets (USER 2027-01-02, docs/design/bottom-order-recursion.md) ----
namespace
{
const std::string RCrypt = "Blood Crypt", RMtn = "Mountain", RCarn = "Rakdos Carnarium", RTow = "Reliquary Tower";
const std::string RIvory = "Ivory Tower", RRing = "Sol Ring", RLoot = "Faithless Looting", RReun = "Cathartic Reunion";
const std::string RBuried = "Buried Alive", RSquee = "Squee, Goblin Nabob", RMaster = "Master of Death", RKrov = "Krovikan Horror";
const std::string RShow = "Fateful Showdown", RDefi = "Collective Defiance";
}   // namespace

// The lists read first to go first, so the keep order is each one backwards.
TEST_CASE("Recursion bottom: a land, a draw card, a recurring card, three mana, then the second of each")
{
    CHECK(RecBot({ RCrypt, RMtn, RCarn, RLoot, RSquee, RKrov, RDefi }) == Names{ RDefi, RKrov, RCarn, RCrypt, RSquee, RLoot, RMtn });
    // four lands never go ahead of the second cards: the fourth mana is kept last
    CHECK(RecBot({ RMtn, RMtn, RMtn, RMtn, RShow, RReun, RSquee }) == Names{ RMtn, RShow, RMtn, RMtn, RSquee, RReun, RMtn });
    // Reliquary Tower only to reach two mana
    CHECK(RecBot({ RTow, RMtn, RLoot, RSquee, RKrov }) == Names{ RKrov, RTow, RSquee, RLoot, RMtn });
    CHECK(RecBot({ RTow, RMtn, RCrypt, RLoot, RSquee, RKrov, RShow }) == Names{ RTow, RShow, RKrov, RCrypt, RSquee, RLoot, RMtn });
}

TEST_CASE("Recursion bottom: Buried Alive takes the first recurring place unless four recurring creatures are in hand")
{
    CHECK(RecBot({ RCrypt, RMtn, RBuried, RSquee, RMaster, RReun, RShow }) == Names{ RMaster, RShow, RSquee, RCrypt, RBuried, RReun, RMtn });
    CHECK(RecBot({ RMtn, RBuried, RSquee, RSquee, RKrov, RMaster }) == Names{ RKrov, RBuried, RMaster, RSquee, RSquee, RMtn });
}

TEST_CASE("Recursion bottom: Krovikan Horror goes ahead of Master of Death once a Squee or Master is kept")
{
    CHECK(RecBot({ RMtn, RSquee, RKrov, RMaster, RLoot }) == Names{ RMaster, RKrov, RSquee, RLoot, RMtn });
    CHECK(RecBot({ RMtn, RKrov, RKrov, RMaster, RLoot }) == Names{ RKrov, RKrov, RMaster, RLoot, RMtn });
}

TEST_CASE("Recursion bottom: Cathartic Reunion first when two lands cast it on turn two, else Faithless Looting")
{
    CHECK(RecBot({ RMtn, RCrypt, RLoot, RReun, RSquee, RIvory }) == Names{ RIvory, RLoot, RCrypt, RSquee, RReun, RMtn });
    CHECK(RecBot({ RMtn, RCarn, RLoot, RReun, RSquee, RIvory }) == Names{ RIvory, RReun, RCarn, RSquee, RLoot, RMtn });   // a bounceland is not the second land
    CHECK(RecBot({ RMtn, RRing, RLoot, RReun, RSquee }) == Names{ RLoot, RRing, RSquee, RReun, RMtn });
    CHECK(RecBot({ RMtn, RLoot, RReun, RSquee }) == Names{ RReun, RSquee, RLoot, RMtn });
}

TEST_CASE("Recursion bottom: ON by default, bottoms only, and the cleanup discard never reads it")
{
    const Names hand{ RCrypt, RMtn, RLoot, RSquee, RKrov, RIvory, RDefi };
    const GameState s = KlOpening(kRec, hand);
    const DecisionProvider& prov = ResolveProvider(s);
    int trials = 0;
    CHECK(prov.ShipsBucketBottoming(s));
    CHECK_FALSE(prov.HasCleanupDiscardPolicy(s));
    CheckWorked(kRec, hand, { RIvory, RDefi });
    const GameState full = KlState({ RCrypt, RMtn, RLoot, RSquee, RKrov, RIvory, RDefi, RMaster, RShow }, { RCrypt, RMtn }, {}, 20, false);
    const std::vector<int> cand = RecursionProvider().CleanupDiscardCandidates(full, nullptr);
    const std::vector<int> shed = RecursionProvider().CleanupDiscardShedOrder(full, nullptr);
    REQUIRE(shed.size() >= 2);
    const auto thrown = [&](int k) { return full.ActivePlayer().hand[static_cast<std::size_t>(shed[static_cast<std::size_t>(k)])].m_name.str(); };
    CHECK(Names{ thrown(0), thrown(1) } == Names{ RKrov, RSquee });   // two over: still the recurring pair, Squee on top of the Horror
    const KlArms off({}, { heurarm::RECURSION_BUCKET_BOTTOM });
    CHECK_FALSE(prov.ShipsBucketBottoming(s));
    CHECK(RecursionProvider().CleanupDiscardCandidates(full, nullptr) == cand);
    CHECK(RecursionProvider().CleanupDiscardShedOrder(full, nullptr) == shed);
    KlBottom(kRec, s, 1, trials);
    CHECK(trials > 0);
}
