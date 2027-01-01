// Unit cover for PiratesProvider (2026-09-26, Pirates onboarding chunk 3): the ROUTING, the tutor
// WIDTH, and the authored cleanup-discard BUCKETS.
//
// Routing is pinned over EVERY decklist in decks/, not just Pirates, because the failure this guards
// is the archetype-neutral misroute class -- a new signature silently capturing some other deck, or
// some other deck's signature capturing this one. The expected table is the provider every deck
// resolved to BEFORE PiratesProvider existed (scripts/provider_audit.py + a direct --batch probe for
// the three unprofiled lists), with exactly one change: Pirates itself, which used to land on
// AntiLifegain via Forerunner of the Coalition's tutor_to_top.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <filesystem>
#include <cctype>
#include <map>
#include <string>
#include <vector>

namespace
{

void EnsureCardsPp()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card MakeCardPp(const std::string& name, int number)
{
    const CardDefinition* def = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(def != nullptr, "card not in cards.json: ", name);
    Card c     = def->card;
    c.m_number = number;
    return c;
}

// A hand card is a NAME-ONLY placeholder in real play (DeckLoader::MakePlaceholder), so the hand is
// built that way here too -- a policy that read the hand card's own masks would pass a test built
// from full cards and fail in the engine.
Card PlaceholderPp(const std::string& name, int number)
{
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

GameState MakeState(const std::vector<std::string>& hand, const std::vector<std::string>& board,
                    int vial_counters = 0)
{
    EnsureCardsPp();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    int num = 1;
    for (const std::string& n : hand) { s.players[0].hand.push_back(PlaceholderPp(n, num++)); }
    for (const std::string& n : board)
    {
        Permanent p;
        p.card              = MakeCardPp(n, num++);
        p.controller_index  = 0;
        p.owner_index       = 0;
        p.entered_this_turn = false;
        if (n == "Aether Vial") { p.charge_counters = vial_counters; }
        s.battlefield.push_back(p);
    }
    return s;
}

std::vector<int> Rank(const GameState& s) { return PiratesProvider().CleanupDiscardCandidates(s, nullptr); }

std::string First(const GameState& s, const std::vector<int>& order)
{
    REQUIRE_FALSE(order.empty());
    return s.players[0].hand[order[0]].m_name.str();
}

int ShedPos(const GameState& s, const std::vector<int>& order, const std::string& name)
{
    for (int k = 0; k < static_cast<int>(order.size()); ++k)
    { if (s.players[0].hand[order[k]].m_name.str() == name) { return k; } }
    return -1;
}

}   // namespace

TEST_CASE("Merfolk cleanup buckets retain early creature, lords, and board-netted sources")
{
    GameState s = MakeState(
        {"Island", "Botanical Sanctum", "Waterlogged Grove", "Kumena's Speaker",
         "Lord of Atlantis", "Master of the Pearl Trident", "Phantasmal Image", "Silvergill Adept"},
        {"Island", "Island"});
    s.phase = Phase::Ending;
    const auto order = MerfolkProvider().CleanupDiscardShedOrder(s, nullptr);
    CHECK(First(s, order) == "Island"); // two board sources allow only two more
    CHECK(ShedPos(s, order, "Kumena's Speaker") > ShedPos(s, order, "Silvergill Adept"));
    CHECK(ShedPos(s, order, "Phantasmal Image") > ShedPos(s, order, "Silvergill Adept"));

    GameState early = MakeState(
        {"Aether Vial", "Island", "Kumena's Speaker", "Lord of Atlantis",
         "Master of the Pearl Trident", "Merfolk Mistbinder", "Silvergill Adept"},
        {"Island"});
    early.turn_number = 1;
    early.phase = Phase::Ending;
    const auto turn_one = MerfolkProvider().CleanupDiscardShedOrder(early, nullptr);
    CHECK(ShedPos(early, turn_one, "Aether Vial") > ShedPos(early, turn_one, "Silvergill Adept"));
    early.turn_number = 2;
    const auto turn_two = MerfolkProvider().CleanupDiscardShedOrder(early, nullptr);
    CHECK(ShedPos(early, turn_two, "Aether Vial") < ShedPos(early, turn_two, "Silvergill Adept"));

    GameState modal = MakeState(
        {"Botanical Sanctum", "Island", "Sink into Stupor", "Spreading Seas",
         "Kumena's Speaker", "Lord of Atlantis", "Master of the Pearl Trident",
         "Silvergill Adept"}, {"Island", "Island"});
    modal.phase = Phase::Ending;
    const auto full = MerfolkProvider().CleanupDiscardShedOrder(modal, nullptr);
    CHECK(First(modal, full) == "Sink into Stupor");
    CHECK(ShedPos(modal, full, "Spreading Seas") < ShedPos(modal, full, "Silvergill Adept"));
    modal.players[0].hand.erase(modal.players[0].hand.begin()); // only one ordinary land remains
    const auto needs_land = MerfolkProvider().CleanupDiscardShedOrder(modal, nullptr);
    CHECK(ShedPos(modal, needs_land, "Sink into Stupor")
          > ShedPos(modal, needs_land, "Spreading Seas"));
}

TEST_CASE("Merfolk casts Phantasmal Image after its other spells, including draw sets")
{
    EnsureCardsPp();
    GameState s;
    const MerfolkProvider provider;
    const CardDefinition* image = CardDatabase::Instance().Lookup("Phantasmal Image");
    const CardDefinition* silvergill = CardDatabase::Instance().Lookup("Silvergill Adept");
    REQUIRE(image != nullptr);
    REQUIRE(silvergill != nullptr);
    for (const char* name : {"Lord of Atlantis", "Master of the Pearl Trident",
                             "Vodalian Hexcatcher", "Spreading Seas"})
    {
        const CardDefinition* other = CardDatabase::Instance().Lookup(name);
        REQUIRE(other != nullptr);
        CHECK(provider.CastOrderRank(s, *other) < provider.CastOrderRank(s, *image));
        CHECK(provider.CastOrderRank(s, *silvergill) < provider.CastOrderRank(s, *other));
    }
    CHECK(provider.CastOrderRank(s, *silvergill) < provider.CastOrderRank(s, *image));
    CHECK(provider.OrderOpaqueCastsByRank());
}

TEST_CASE("Aether Vial puts Phantasmal Image in as a copy of a Merfolk lord")
{
    GameState s = MakeState({"Phantasmal Image"}, {"Aether Vial", "Vodalian Hexcatcher"}, 2);
    const MerfolkProvider provider;
    s.m_provider = &provider;
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto vial = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    {
        return std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
        { return a.kind == Action::Kind::ActivateVial
              && a.card_name == "Phantasmal Image"; });
    });
    REQUIRE(vial != plans.end());
    TurnSolver::ApplyPlan(s, *vial, true);
    const auto copied = std::find_if(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& p)
    { return p.card.m_number == 1; });
    REQUIRE(copied != s.battlefield.end());
    CHECK(copied->card.m_name.str() == "Vodalian Hexcatcher");
    CHECK(copied->copy_printed_name.str() == "Phantasmal Image");
    CHECK(CardHasSubtype(copied->card, "Illusion"));
}

TEST_CASE("Merfolk kicks Tide Shaper only to create the first opposing Island")
{
    EnsureCardsPp();
    GameState s;
    s.active_player_index = 0;
    Permanent own;
    own.card = MakeCardPp("Island", 100);
    own.controller_index = own.owner_index = 0;
    s.battlefield.push_back(own);
    Permanent opponent;
    opponent.card = MakeCardPp("Botanical Sanctum", 101);
    opponent.controller_index = opponent.owner_index = 1;
    s.battlefield.push_back(opponent);
    opponent.card = MakeCardPp("Waterlogged Grove", 102);
    s.battlefield.push_back(opponent);

    const MerfolkProvider provider;
    CHECK(provider.KickedIslandizeTargets(s, 0) == std::vector<int>{101});
    CHECK(GenericProvider().KickedIslandizeTargets(s, 0) == std::vector<int>{100, 101, 102});

    Permanent seas;
    seas.card = MakeCardPp("Spreading Seas", 103);
    seas.controller_index = seas.owner_index = 0;
    seas.aura_attached_to = 101;
    s.battlefield.push_back(seas);
    CHECK(provider.KickedIslandizeTargets(s, 0).empty());

    s.battlefield.pop_back();
    Permanent shaper;
    shaper.card = MakeCardPp("Tide Shaper", 104);
    shaper.controller_index = shaper.owner_index = 0;
    shaper.islandize_target = 101;
    s.battlefield.push_back(shaper);
    CHECK(provider.KickedIslandizeTargets(s, 0).empty());

    s.battlefield.clear();
    CHECK(provider.KickedIslandizeTargets(s, 0).empty());
    CHECK(GenericProvider().KickedIslandizeTargets(s, 0) == std::vector<int>{0});
}

TEST_CASE("Pirates routing: every deck in decks/ resolves exactly as before, Pirates to PiratesProvider")
{
    EnsureCardsPp();
    const std::map<std::string, std::string> expected = {
        {"Angels", "Angels"},                 {"Anti-Lifegain", "AntiLifegain"},
        {"Auras", "Auras"},                   {"Breaching Dragonstorm", "BreachingDragonstorm"},
        {"Extra Turns", "ExtraTurns"},       {"Kithkin", "Kithkin"},
        {"Creature Giving", "CreatureGiving"}, {"Critter Lifegain", "CritterLifegain"}, {"Lifegain Heliod Combo", "LifegainHeliodCombo"},
        {"Clerics", "Clerics"},
        {"Dragons", "Dragons"},               {"Dragonstorm", "Dragonstorm"},
        {"Gods", "Gods"},
        {"Eldrazi Displacer Flicker", "EldraziFlicker"}, {"Five Colour", "FiveColour"},
        {"Fluctuator", "Fluctuator"},         {"Fungus", "Fungus"},
        {"Elves", "Elves"},   // Stage 4a (2026-11-26): ElvesProvider (since 2026-12-06 a thin deck over the shared ElvesBaseProvider, which derives from SelesnyaLifegainProvider), routed above selesnya
        // Wellwisher Elves (Stage 4a, 2026-12-06): WellwisherElvesProvider, the second thin deck over ElvesBaseProvider,
        // routed ABOVE `elves` by Imperious Perfect's Elf-token tap_token_cost / Dwynen's attack lifegain per attacking Elf.
        // It rode ElvesProvider before (Joraga Warcaller / Allosaurus Shepherd set `elves`).
        {"Wellwisher Elves", "WellwisherElves"},
        {"Giants", "Giants"},                 {"Goblins", "Goblins"},
        {"Hinata", "Hinata"},                {"Kitty Equipment", "Equipment"},
        {"Knights", "Knights"},               {"Melira Pod", "MeliraPod"},
        {"Minotaur", "Minotaur"},             {"Mirrorwing Dragon", "Mirrorwing"},
        {"Snow", "Snow"},                     {"Stompy Surprise", "Stompy"},
        {"Burn", "Burn"},                     {"Slivers", "Vial"},
        {"Zombies", "Zombies"},
        // Black Drain (Stage 4a, 2026-12-04): BlackDrainProvider (derives from PreventDamageProvider, which it rode
        // through Vito / Sanguine Bond), routed by its own signature just above prevent_damage.
        {"Black Drain", "BlackDrain"},
        {"Treasure Hunt", "TreasureHunt"},
        // WhiteKnights (adopted 2026-09-26 on the other machine; met this table at the 2026-09-27
        // rebase): the second shipping Knight list, routed by its own signature ABOVE Knights --
        // see the WhiteKnightsProvider note in DecisionProviders.cpp.
        {"White Knights", "WhiteKnights"},
        // Unprofiled lists (no .profile.json): pinned from a direct --batch probe of the pre-change
        // binary so a future signature cannot capture them unnoticed either.
        // Unpredictable Cyclone: CycloneProvider since phase 3 (2026-10-27) -- the Cyclone / Curator entries
        // carry its signature params; it rode AntiLifegain (Scalding Tarn's fetch_land_types) before.
        // Mill now routes by its dedicated mill signature, above fetch-land AntiLifegain.
        {"Mill", "Mill"},                     {"Unpredictable Cyclone", "Cyclone"},
        {"Boars", "Boars"},   // Boars I1: own provider (Flinthoof's self_haste_cost), above the fetchlands' anti
        // Beasts: its own mechanics route above Herald of Ilharg's Boars signature.
        {"Beasts", "Beasts"},
        {"Sea Creatures", "SeaCreatures"},   // Sea I1: own provider (interim staple signature), above the fetchlands' anti
        // Morph (onboarded 2026-11-11, INT-1): MorphProvider, routed at the TOP by its own signature -- it
        // would otherwise ride AntiLifegain via Wooded Foothills' fetch.
        {"Morph", "Morph"},
        // THE ONE CHANGE: was AntiLifegain (Forerunner of the Coalition's tutor_to_top).
        {"Pirates", "Pirates"},
        // Prevent Damage (onboarded 2026-09-27): routed at the TOP by its own signature (Tamanoa /
        // Manabarbs / Vito / Dina) -- it would otherwise ride AntiLifegain via Living Wish's
        // tutor_to_hand. See the PreventDamageProvider note in DecisionProviders.h.
        {"Prevent Damage", "PreventDamage"},
        {"Maze's End", "MazesEnd"},   // Maze's End I1: own provider (alt_win_distinct_named_count / etb_tap_subtype_draw / damage_all_creatures_x_per_subtype), routed first
        {"Storage Lands", "StorageLands"},   // Storage Lands Stage 4a (2026-11-28): own provider (Drop of Honey / Fall of the Titans / Tinder Farm / green storage), routed first; rode Generic before
        {"Worldfire", "Worldfire"},   // Worldfire Stage 2: own provider (exile_all_permanents_hands_graveyards / each_player_life_becomes, or a suspend creature), routed first
        {"Enchanted Evening", "EnchantedEvening"},   // onboarding 2026-11-25: own provider (grants_other_enchantments_shroud / draw_on_cast_types), routed first
        // SelesnyaLifegain (onboarded 2026-09-30): its OWN provider, routed at the top of the chain.
        // This pin previously read "Stompy", recording a MEASURED capture: Craterhoef's
        // etb_team_pump_per_creature and Priest of Titania / Elvish Archdruid's creature-side
        // mana_per_creature_subtype EACH set `stompy` alone, so the deck inherited StompyProvider's
        // cast order and cleanup-discard buckets from the moment its first card was implemented.
        // It also had to clear `critter` (returned above `stompy`), which a naive Ageless Entity /
        // Nykthos Paragon modelling would have set. Both are now cleared two ways: the deck has its
        // own nine-param signature routed above both, AND neither payoff card uses the legacy ints
        // (`*_that_many` bools instead), so the critter signature is never set in the first place.
        // SelesnyaLifegainProvider is an EMPTY DeckProvider derivation -- play-neutral by
        // construction -- so this change of routing is a change of NAME and of future extension
        // point, not of play. See its declaration in DecisionProviders.h.
        {"Selesnya Lifegain", "SelesnyaLifegain"},
        // Soldiers (onboarding 2026-10-04): its own `soldiers` signature (Harbin / Thalia / Thalia's
        // Lieutenant / Recruitment Officer / Rick params) routes ABOVE goblin (three sac
        // outlets) and anti (two creature tutors) -- and the Angels term it used to trip (Champion of
        // the Parish's self-counter watcher) is now keyed on an ["Angel"] filter. Stage 4a gave it
        // SoldiersProvider (an empty derivation of VialProvider) so it no longer shares Slivers's.
        {"Soldiers", "Soldiers"},
        // Bruna (onboarding 2026-10-05): its own `bruna` signature (Bruna, Light of Alabaster's
        // attack_gather_auras) routes at the TOP -- Open the Armory's and Glittering Wish's
        // tutor_to_hand would otherwise route it to AntiLifegain (a greedy shuffle-order tutor pick).
        {"Bruna", "Bruna"},
        // Hydras (committed as-is 2026-10-08; analysed from 2026-11-10). Pinned to Generic until Stage 4a
        // gave it HydrasProvider: its own `hydras` signature (land_tap_bonus on Vernal Bloom / Nissa /
        // Gauntlet of Power, Gauntlet's chosen_color_pump) routes FIRST, above `goblin` (Gargos's
        // reduces_spell_subtype) and `fungus`.
        {"Hydras", "Hydras"},
        // Landfall (onboarded 2026-10-15): its own `landfall` signature (the landfall-PAYOFF params of
        // Baloths / Omnath / Avenger / Phylath / Khalni Heart Expedition) routes ABOVE `selesnya` --
        // Genesis Wave's reveal_x_put_permanents alone would otherwise capture it into
        // SelesnyaLifegainProvider (the capture this pin recorded before Stage 4a). LandfallProvider
        // is an empty DeckProvider derivation, as SelesnyaLifegainProvider is, so the move is
        // play-neutral by construction.
        {"Landfall", "Landfall"},
        // Galadriel (onboarded 2026-10-17): its own `galadriel` signature (Galadriel of Lothlorien's
        // scry_reveal_land_to_battlefield, The Grey Havens' mana_colors_of_graveyard_legends). Rode
        // Generic before Stage 4a; GaladrielProvider is an empty DeckProvider derivation.
        {"Galadriel", "Galadriel"},
        // Colossus Hammer (onboarded 2026-10-17): its OWN provider, routed by the three attach routes
        // no other deck carries (Raubahn's attack_attach_equipment, Magnetic Theft's
        // attach_target_equipment, Lizard Blades' reconfigure_cost) -- never KittyEquipment's
        // EquipmentProvider, which Kor Duelist / Sigarda's Aid / Ardenn would otherwise select.
        {"Colossus Hammer", "ColossusHammer"},
        // NivMizzetCombo (onboarded 2026-10-17): its own `niv` signature (draw_trigger_damage,
        // cast_trigger_instant_sorcery_draw, aura_damage_trigger_draw, soulbond_damage_trigger_draw).
        // Rode Generic before Stage 4a; NivMizzetComboProvider is an empty DeckProvider derivation.
        {"NivMizzetCombo", "NivMizzetCombo"},
        // Vampires (onboarding 2026-10-18, Stage 4a): its OWN provider, routed at the top by Vampires-
        // only params (Falkenrath Pit Fighter / Stromkirk Condemned / Voldaren Estate / Bloodghast).
        // Without it the deck would ride GoblinsProvider (Pit Fighter's sac_creature_outlet) and, once
        // Markov Baron's convoke lands, MeliraPodProvider; before this onboarding it rode Vial, which
        // VampiresProvider derives from. The list file is decks/Vampires/Vampire.cod (the user's name).
        {"Vampires", "Vampires"},
        // Last Stand (onboarding 2026-12-24, Stage 2): its OWN provider (LastStandProvider, main-2-only, the
        // reviewed-75 proofs and the discard keep buckets), routed by its `last_stand` signature.
        {"Last Stand", "LastStand"},
        // AccomplishedAlchemist (onboarding 2026-10-18): its OWN provider (Stage 4a, chunk C1), routed
        // ABOVE `selesnya` by Stroke of Genius's draw_target_player OR Weather the Storm's storm. This
        // pin read "SelesnyaLifegain" until then -- a MEASURED capture (Accomplished Alchemist's
        // mana_per_life_gained) -- and AccomplishedAlchemistProvider DERIVES from SelesnyaLifegainProvider,
        // so the move is play-neutral by construction (it inherits the Selesnya discard buckets).
        {"Accomplished Alchemist", "AccomplishedAlchemist"},
        // LandfallElementals (onboarded 2026-10-18): its own `lfe` signature (Risen Reef's
        // enters_look_top_land_or_hand). Would otherwise
        // ride AntiLifegainProvider (Flamekin Harbinger's tutor_to_top) or VialProvider (Aether Vial);
        // LandfallElementalsProvider is an empty DeckProvider derivation.
        {"Landfall Elementals", "LandfallElementals"},
        // Midrange Burn is intentionally separate from the low-curve Burn provider:
        // Chandra and Incinerator need their own cast/legend ordering.
        {"Midrange Burn", "MidrangeBurn"},
        // 1 Drop Burn (onboarding 2026-11-17, Stage 4a): an empty DeckProvider derivation routed by Needle
        // Drop / Vexing Devil; it rode Generic before.
        {"1 Drop Burn", "OneDropBurn"},
        {"Modern RW Burn", "ModernRwBurn"},
        // Image's copy-target policy and Tide/Seas land effects belong to Merfolk's own provider.
        {"Merfolk", "Merfolk"},
        // Prophets, Mihail, Seahunter and City use the dedicated Turns provider.
        {"Merfolk Turns", "MerfolkTurns"},
        // Shadowborn Apostle (onboarding 2026-11-03): its OWN provider, routed at the TOP by Lake of the
        // Dead's entry replacement OR Profane Tutor's suspended to-hand tutor (and, once INT-2/INT-3
        // land, the Apostle's sacrifice-six activation and Thrumming Stone's ripple grant). Without it
        // Demonic Tutor / Diabolic Intent / Profane Tutor's tutor_to_hand would capture it into
        // AntiLifegainProvider.
        {"Shadowborn Apostle", "ShadowbornApostle"},
        // Kithkin has its own provider for its Vial charge and creature subtype policy.
        {"Kithkin", "Kithkin"},
        // GSZ can create a Chariot/Greaves host after the initial action set is built.
        {"Jumbo Cactuar", "JumboCactuar"},
        // Martyr Lifegain (onboarding 2026-11-10): its own MartyrLifegainProvider, an empty derivation
        // of EquipmentProvider (the provider Umezawa's Jitte routed it to), routed above `equipment`.
        {"Martyr Lifegain", "MartyrLifegain"},
        // Spirits (onboarding 2026-11-13): its own SpiritsProvider (an empty-of-judgement DeckProvider
        // derivation holding a lossless fetch surface), routed above `anti` (Flooded Strand's
        // fetch_land_types), `goblin` and `vial && slivers` by the Spirit-keyed lords / Geist of Saint
        // Traft's end-of-combat Angel / affinity for Spirits. It rode Vial (Aether Vial) before its own
        // cards landed.
        {"Spirits", "Spirits"},
        // Red Elementals (onboarding 2026-11-14, Stage 4a): its own RedElementalsProvider (a DeckProvider
        // derivation holding the champion / Thunderkin heuristics and the USER's Nova Chaser main-2 rule),
        // routed ABOVE `morph` by Nova Chaser's champion_subtype, Thunderkin Awakener's
        // attack_trigger_reanimate or an Elemental's unearth_cost. It rode MorphProvider by accident
        // (endstep_sacrifice_self / Firecat's morph_cost / Legion Leadership's trick_double_power).
        {"Red Elementals", "RedElementals"},
        // Stuffy Doll: it rode ModernRwBurnProvider by accident (Arid Mesa's fetch_land_types sets `anti`
        // and the NAME "Inspiring Vantage" sets `modern_rw_burn`). Design step 10 routes it to its own
        // StuffyDollProvider ABOVE that chain (self_ping_damage / aura_host_damage_back / the en-Kor
        // shield + pull / Spiteful Sliver's grant; docs/design/damage-reflection-pipeline.md section 8).
        {"Stuffy Doll", "StuffyDoll"},
        // Creature Burn (onboarding 2026-11-20, Stage 4a): its own CreatureBurnProvider, an empty-but-one-hook
        // derivation of RedElementalsProvider (the provider it rode on Hellspark Elemental's unearth_cost), routed
        // ABOVE `redelem` on six cards' params (tap_ping_damage, vanishing_counters, ltb_damage_any,
        // opp_may_take_damage_instead_of_draw, etb_target_creature_pump_power).
        {"Creature Burn", "CreatureBurn"},
        // Blood Sun (design step 3, 2026-11-20): it rode GenericProvider; BloodSunProvider routes it by Blood Sun's
        // own lands_lose_nonmana_abilities, ABOVE `anti` (docs/design/blood-sun-pipeline.md section 10.3).
        {"Blood Sun", "BloodSun"},
        // Treefolk's Forestcycling and power scaling route to its own provider.
        {"Treefolk", "Treefolk"},
        // Walls (2026-12-01): WallsProvider, routed above stompy/anti on defender_attack_grant_cost /
        // defenders_can_attack / mana_per_creature_keyword (Assault Formation, Arcades, Overgrown Battlement).
        {"Walls", "Walls"},
        // Keep Mana (2026-12-03): KeepManaProvider, routed above anti/goblin on retains_unspent_green_mana /
        // end_step_untap_lands / each_upkeep_untap_all / reduces_spell_subtype_colorless_only (Omnath, Wilderness
        // Reclamation, Awakening, Eye of Ugin). Before its own routing it rode AntiLifegain (Misty Rainforest).
        {"Keep Mana", "KeepMana"},
        // High mana value burn cards use their own searched target and reveal policy.
        {"CMC Burn", "CmcBurn"},
        // Isochron Scepter imprint policy routes this burn list to its own provider.
        {"Creatureless Burn", "CreaturelessBurn"},
        // Donate's Illusions, Persecutor, and exchange choices use DonateProvider.
        {"Donate", "Donate"},
        // Buyback (2026-12-13): BuybackProvider; its folder became "profiled" when the Stage 4 profile landed (72836bf1c).
        {"Buyback", "Buyback"},
        // Coin Flip (2026-12-09): CoinFlipProvider, routed on the coin-flip card params (Krark's Thumb,
        // Tavern Scoundrel, Frenetic Efreet); its folder became "profiled" when the Stage 4 profile landed.
        {"Coin Flip", "CoinFlip"},
        // Modern Auras (2026-12-12): ModernAurasProvider, routed on Silhana Ledgewalker plus Keen Sense or
        // Dryad Arbor, ahead of the Niv signature that Keen Sense's damage-draw would otherwise set.
        {"Modern Auras", "ModernAuras"},
        // Shades (2026-12-15): ShadesProvider, routed FIRST on extort / x_drain_each_opponent /
        // tutor_count_from_graveyard / destroy_opp_creatures_planeswalkers / a Swamp land_tap_bonus (without it the
        // list would ride HydrasProvider); its folder became "profiled" when the Stage 4 profile landed (2975dfff9).
        {"Shades", "Shades"},
        // Green Stompy (2026-12-20): GreenStompyProvider, routed FIRST on Primalcrux / Overwhelming Stampede /
        // Indrik Stomphowler params (without it the list would ride HydrasProvider: Primordial Hydra).
        {"Green Stompy", "GreenStompy"},
        // Firebreathing (2026-12-23): FirebreathingProvider, routed above Dragons on Braid's cumulative red upkeep or
        // Comet Storm's per-kick targets plus a Phyrexian firebreather; its folder landed profiled in 560305171.
        {"Firebreathing", "Firebreathing"},
        // Cipher (2026-12-24): CipherProvider, routed on `cipher` / Sentinel Tower ahead of EldraziFlicker (Hidden
        // Strings carries etb_untap_lands).
        {"Cipher", "Cipher"},
        // Panglacial Ramp (2026-12-26): PanglacialRampProvider, routed first of all (Mirari's Wake's land-tap bonus with
        // Debt to the Deathless's X drain, a signature no other deck carries).
        {"Panglacial Ramp", "PanglacialRamp"},
        // Cantrips (2026-12-22): CantripsProvider, routed by its instant/sorcery cast-trigger payoffs (damage to
        // each opponent, or keyworded tokens); generic cantrips are not signatures. Pinned once its profile landed.
        {"Cantrips", "Cantrips"},
        // Wild Pair (2026-12-25): WildPairProvider (cast order, Dreadnought/Ashen Rider prunes, Iona colour, discard
        // buckets), routed on the Wild Pair card.
        {"Wild Pair", "WildPair"},
        // Flicker (Stage 4a, 2026-12-21): FlickerProvider (an empty derivation of AntiLifegainProvider, the provider it
        // rode by accident via Windswept Heath / Misty Rainforest's fetch_land_types), routed above `anti` on
        // Soulherder / Aether Channeler / Venser / Teleportation Circle params.
        {"Flicker", "Flicker"},
        {"Recursion", "Recursion"},
        {"Grozoth", "Grozoth"},
        {"Shrines", "Shrines"},   // onboarding 2026-12-27: ShrinesProvider (the per-Shrine triggers), above Sterling Grove's EnchantedEvening
        // Curses (2026-12-24): CursesProvider, routed FIRST on enchant_player (the five Curses) /
        // destroy_target_unenchanted (Brainspoil); without it the list would ride Generic.
        {"Curses", "Curses"},
        // Planeswalkers (2026-12-24): PlaneswalkersProvider. Profiled 2026-12-31, so the folder count below includes it.
        {"Planeswalkers", "Planeswalkers"},
    };

    namespace fs = std::filesystem;
    const fs::path root = ResolveHeuristicDefaultsPath("decks");
    REQUIRE(fs::is_directory(root));
    int checked = 0;
    for (const auto& [folder, want] : expected)
    {
        fs::path deck;
        for (const char* ext : {".cod", ".txt"})
        {
            const fs::path cand = root / folder / (folder + ext);
            if (fs::exists(cand)) { deck = cand; break; }
            // decks/Soldiers/soldiers.cod: a lower-cased list name inside its folder.
            std::string lower = folder;
            for (char& ch : lower) { ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); }
            const fs::path cand_lc = root / folder / (lower + ext);
            if (fs::exists(cand_lc)) { deck = cand_lc; break; }
        }
        // decks/Vampires/Vampire.cod: the folder's ONLY decklist under another name.
        if (deck.empty())
        {
            std::vector<fs::path> lists;
            for (const auto& e : fs::directory_iterator(root / folder))
            {
                const std::string ext = e.path().extension().string();
                if (e.is_regular_file() && (ext == ".cod" || ext == ".txt")) { lists.push_back(e.path()); }
            }
            if (lists.size() == 1) { deck = lists.front(); }
        }
        REQUIRE_MESSAGE(!deck.empty(), "no decklist for ", folder);
        const DecisionProvider& p = DetectDecisionProvider(DeckLoader::LoadFromFile(deck));
        CHECK_MESSAGE(std::string(p.Name()) == want, folder, " routed to ", std::string(p.Name()), ", expected ", want);
        ++checked;
    }
    // A NEW decklist must be added to the table above (its routing decided, not defaulted).
    // Artifact-only directories from keep-table generation are not decklists.
    int folders = 0;
    for (const auto& e : fs::directory_iterator(root))
    {
        if (!e.is_directory()) { continue; }
        bool has_list = false;
        bool has_profile = false;
        for (const auto& f : fs::directory_iterator(e.path()))
        {
            if (!f.is_regular_file()) { continue; }
            if (f.path().extension() == ".cod" || f.path().extension() == ".txt") { has_list = true; }
            const std::string name = f.path().filename().string();
            const std::string suffix = ".profile.json";
            if (name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
            { has_profile = true; }
        }
        // A newly committed deck can be routed before its profile exists. An unlisted
        // local decklist is counted once its profile makes it a suite-ready deck.
        const bool listed = expected.find(e.path().filename().string()) != expected.end();
        if (has_list && (listed || has_profile)) { ++folders; }
    }
    CHECK_MESSAGE(folders == checked, "decks/ holds ", folders, " listed or profiled decklist folders but the table pins ", checked,
                  " -- add the new deck's expected provider here");
}

TEST_CASE("Pirates routing: the signature survives cutting any ONE of its five cards")
{
    EnsureCardsPp();
    const Decklist full = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Pirates/Pirates.cod"));
    for (const char* cut : {"Daring Buccaneer", "Kitesail Larcenist", "Dire Fleet Captain",
                            "Malcolm, the Eyes", "Forerunner of the Coalition"})
    {
        Decklist d = full;
        d.mainboard.erase(std::remove_if(d.mainboard.begin(), d.mainboard.end(),
                                         [&](const Card& c) { return c.m_name.str() == cut; }),
                          d.mainboard.end());
        CHECK_MESSAGE(std::string(DetectDecisionProvider(d).Name()) == "Pirates", "cutting ", cut);
    }
}

TEST_CASE("Vampires routing: the signature survives cutting any ONE of its four A2 cards")
{
    EnsureCardsPp();
    const Decklist full = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Vampires/Vampires.cod"));
    for (const char* cut : {"Falkenrath Pit Fighter", "Stromkirk Condemned", "Voldaren Estate", "Bloodghast"})
    {
        Decklist d = full;
        d.mainboard.erase(std::remove_if(d.mainboard.begin(), d.mainboard.end(),
                                         [&](const Card& c) { return c.m_name.str() == cut; }),
                          d.mainboard.end());
        CHECK_MESSAGE(std::string(DetectDecisionProvider(d).Name()) == "Vampires", "cutting ", cut);
    }
}

TEST_CASE("Pirates discard: a surplus land is shed before any threat")
{
    // Four lands on board already meet the source target, so the Mountain is pure overflow.
    const GameState s = MakeState(
        {"Siren Stormtamer", "Daring Buccaneer", "Goblin Tomb Raider", "Staunch Crewmate",
         "Corsair Captain", "Metallic Mimic", "Dire Fleet Captain", "Mountain"},
        {"Mountain", "Spirebluff Canal", "Secluded Courtyard", "Blackcleave Cliffs"});
    CHECK(First(s, Rank(s)) == "Mountain");
}

TEST_CASE("Pirates discard: with no surplus mana, the weakest threat goes -- never the lord")
{
    // The max-MV fallback would pitch a 3-drop (Corsair Captain / Adaptive Automaton / Forerunner).
    const GameState s = MakeState(
        {"Siren Stormtamer", "Daring Buccaneer", "Goblin Tomb Raider", "Staunch Crewmate",
         "Corsair Captain", "Adaptive Automaton", "Forerunner of the Coalition", "Metallic Mimic"},
        {"Mountain", "Spirebluff Canal", "Secluded Courtyard", "Blackcleave Cliffs"});
    const std::vector<int> order = Rank(s);
    CHECK(First(s, order) == "Siren Stormtamer");
    CHECK(ShedPos(s, order, "Corsair Captain") > ShedPos(s, order, "Goblin Tomb Raider"));
    CHECK(ShedPos(s, order, "Adaptive Automaton") > ShedPos(s, order, "Staunch Crewmate"));
    // The two lords are the last two cards the policy would let go.
    CHECK(ShedPos(s, order, "Corsair Captain") >= 6);
    CHECK(ShedPos(s, order, "Adaptive Automaton") >= 6);
}

TEST_CASE("Pirates discard: a Vial on board makes a second Vial the first thing shed")
{
    const GameState s = MakeState(
        {"Aether Vial", "Siren Stormtamer", "Daring Buccaneer", "Goblin Tomb Raider",
         "Staunch Crewmate", "Corsair Captain", "Metallic Mimic", "Kitesail Larcenist"},
        {"Aether Vial", "Mountain", "Spirebluff Canal", "Secluded Courtyard", "Fiery Islet"}, 1);
    CHECK(First(s, Rank(s)) == "Aether Vial");
}

TEST_CASE("Pirates discard: mana-starved (2 lands reachable, no Vial on board) the Vial is KEPT over a weak threat")
{
    const GameState s = MakeState(
        {"Aether Vial", "Siren Stormtamer", "Daring Buccaneer", "Goblin Tomb Raider",
         "Staunch Crewmate", "Corsair Captain", "Metallic Mimic", "Spirebluff Canal"},
        {"Mountain"});
    const std::vector<int> order = Rank(s);
    CHECK(ShedPos(s, order, "Aether Vial") > ShedPos(s, order, "Siren Stormtamer"));
    CHECK(ShedPos(s, order, "Spirebluff Canal") > ShedPos(s, order, "Siren Stormtamer"));
}

TEST_CASE("Pirates discard: among surplus lands the narrowest goes first, a Fiery Islet last")
{
    const GameState s = MakeState(
        {"Mountain", "Fiery Islet", "Spirebluff Canal", "Corsair Captain", "Metallic Mimic",
         "Dire Fleet Captain", "Staunch Crewmate", "Adaptive Automaton"},
        {"Mountain", "Spirebluff Canal", "Secluded Courtyard", "Blackcleave Cliffs"});
    const std::vector<int> order = Rank(s);
    CHECK(First(s, order) == "Mountain");
    CHECK(ShedPos(s, order, "Fiery Islet") > ShedPos(s, order, "Spirebluff Canal"));
    CHECK(ShedPos(s, order, "Fiery Islet") < ShedPos(s, order, "Staunch Crewmate"));
}

TEST_CASE("Pirates discard: a colour-fixing land is kept over a redundant one")
{
    // One Mountain on board, hand wants U (Crewmate, Corsair) and B (Dire Fleet Captain). The land
    // that adds a missing colour is kept; the second Mountain is the surplus. Need = 3 more sources,
    // hand holds 4 lands -> exactly one land is overflow.
    const GameState s = MakeState(
        {"Mountain", "Spirebluff Canal", "Blackcleave Cliffs", "Fiery Islet",
         "Staunch Crewmate", "Corsair Captain", "Dire Fleet Captain", "Metallic Mimic"},
        {"Mountain"});
    CHECK(First(s, Rank(s)) == "Mountain");
}

TEST_CASE("Pirates discard: the ranking names EVERY hand card (no max-MV fall-through)")
{
    const GameState s = MakeState(
        {"Lightning Bolt", "Malcolm, the Eyes", "Aether Vial", "Unclaimed Territory",
         "Goblin Tomb Raider", "Forerunner of the Coalition", "Adaptive Automaton", "Kitesail Larcenist",
         "Siren Stormtamer"},
        {"Mountain", "Mountain"});
    const std::vector<int> order = Rank(s);
    CHECK(order.size() == s.players[0].hand.size());
}

TEST_CASE("Pirates ETB dig: same-name copies fold onto the first; index 0 is the base rule's pick")
{
    // Pirates 5d sweep gi14: top four = Aether Vial, Aether Vial, Siren Stormtamer, Goblin Tomb
    // Raider. The base list (all four) put the Raider at rank 3, outside the axis's 3-slot window.
    std::vector<Card> examined;
    for (const char* n : {"Aether Vial", "Aether Vial", "Siren Stormtamer", "Goblin Tomb Raider"})
    {
        Card c;
        c.m_name = n;
        c.RehashName();
        c.m_number = static_cast<int>(examined.size()) + 1;
        examined.push_back(c);
    }
    const std::vector<int> legal = {0, 1, 2, 3};
    GameState s;
    const std::vector<int> ranked = PiratesProvider().EtbDigCandidates(s, 0, examined, legal);
    CHECK(ranked == std::vector<int>{0, 2, 3});
    CHECK(PiratesProvider().EtbDigSearchWidth() >= 4);   // every distinct name of a 4-card look
    // The base provider is untouched (other decks: Acclaimed Contender keeps look order + copies).
    CHECK(GenericProvider().EtbDigCandidates(s, 0, examined, legal) == legal);
    CHECK(GenericProvider().EtbDigSearchWidth() == 0);
}

// ---- USER review of the discard policy (2026-09-27) ----------------------------------------------

TEST_CASE("Pirates discard: with 1 land total and no Vial out, the 3-drops go first (cannot be played)")
{
    GameState s = MakeState({"Corsair Captain", "Adaptive Automaton", "Goblin Tomb Raider", "Siren Stormtamer",
                             "Daring Buccaneer", "Staunch Crewmate", "Metallic Mimic", "Forerunner of the Coalition"},
                            {"Spirebluff Canal"});
    const std::vector<int> r = Rank(s);
    const int corsair = ShedPos(s, r, "Corsair Captain"), autom = ShedPos(s, r, "Adaptive Automaton"),
              fore = ShedPos(s, r, "Forerunner of the Coalition");
    for (const char* cheap : {"Goblin Tomb Raider", "Siren Stormtamer", "Daring Buccaneer"})
    {
        CAPTURE(cheap);
        CHECK(corsair < ShedPos(s, r, cheap));
        CHECK(autom   < ShedPos(s, r, cheap));
        CHECK(fore    < ShedPos(s, r, cheap));
    }
}

TEST_CASE("Pirates discard: 1 land out with lands 2 and 3 in hand keeps a 2-drop and a 3-drop by value")
{
    GameState s = MakeState({"Island", "Mountain", "Corsair Captain", "Metallic Mimic", "Siren Stormtamer",
                             "Goblin Tomb Raider", "Staunch Crewmate", "Adaptive Automaton"},
                            {"Spirebluff Canal"});
    const std::vector<int> r = Rank(s);
    // The curve (2 mana next turn, then 3, 3) is Mimic -> Corsair -> Automaton; the off-plan cards go
    // first, the kept lands last.
    CHECK(First(s, r) == "Siren Stormtamer");
    for (const char* off : {"Siren Stormtamer", "Goblin Tomb Raider", "Staunch Crewmate"})
    {
        CAPTURE(off);
        CHECK(ShedPos(s, r, off) < ShedPos(s, r, "Metallic Mimic"));
        CHECK(ShedPos(s, r, off) < ShedPos(s, r, "Corsair Captain"));
    }
    CHECK(ShedPos(s, r, "Corsair Captain") < ShedPos(s, r, "Island"));
    CHECK(ShedPos(s, r, "Corsair Captain") < ShedPos(s, r, "Mountain"));
}

TEST_CASE("Pirates discard: Metallic Mimic ranks below Dire Fleet Captain except on turn 1")
{
    for (int turn : {1, 5})
    {
        CAPTURE(turn);
        GameState s = MakeState({"Metallic Mimic", "Dire Fleet Captain", "Mountain", "Mountain", "Spirebluff Canal",
                                 "Fiery Islet", "Mountain", "Mountain"},
                                {"Blackcleave Cliffs"});
        s.turn_number = turn;
        const std::vector<int> r = Rank(s);
        const bool mimic_first = ShedPos(s, r, "Metallic Mimic") < ShedPos(s, r, "Dire Fleet Captain");
        CHECK(mimic_first == (turn != 1));
    }
}

TEST_CASE("Pirates discard: the Vial is a turn-1 keep -- shed at end of turn 2 unless mana-starved")
{
    // Turn 2, 2 lands out + 1 in hand = 3 reachable: the Vial is surplus and goes before any threat.
    GameState s = MakeState({"Aether Vial", "Mountain", "Siren Stormtamer", "Goblin Tomb Raider", "Daring Buccaneer",
                             "Staunch Crewmate", "Metallic Mimic", "Corsair Captain"},
                            {"Spirebluff Canal", "Unclaimed Territory"});
    s.turn_number = 2;
    std::vector<int> r = Rank(s);
    CHECK(First(s, r) == "Aether Vial");
    // Mana-starved (1 land out, none in hand): the Vial is kept over a weak threat.
    GameState t = MakeState({"Aether Vial", "Siren Stormtamer", "Goblin Tomb Raider", "Daring Buccaneer",
                             "Staunch Crewmate", "Metallic Mimic", "Corsair Captain", "Adaptive Automaton"},
                            {"Spirebluff Canal"});
    t.turn_number = 2;
    r = Rank(t);
    CHECK(ShedPos(t, r, "Siren Stormtamer") < ShedPos(t, r, "Aether Vial"));
}

TEST_CASE("AccomplishedAlchemist routing: the signature survives cutting any of its cards")
{
    EnsureCardsPp();
    const Decklist full = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(
        "decks/Accomplished Alchemist/Accomplished Alchemist.cod"));
    CHECK(std::string(DetectDecisionProvider(full).Name()) == "AccomplishedAlchemist");
    for (const char* cut : { "Stroke of Genius", "Weather the Storm" })
    {
        Decklist d = full;
        d.mainboard.erase(std::remove_if(d.mainboard.begin(), d.mainboard.end(),
                                         [&](const Card& c) { return c.m_name.str() == cut; }),
                          d.mainboard.end());
        CHECK_MESSAGE(std::string(DetectDecisionProvider(d).Name()) == "AccomplishedAlchemist", "cutting ", cut);
    }
    // Chunk C2a: the untappers carry the signature too -- cutting BOTH chunk-A/B cards still routes here,
    // and so does a list keeping only one untapper.
    for (const char* keep : { "Crab Umbra", "Staff of Domination", "Seedcradle Witch" })
    {
        Decklist d = full;
        d.mainboard.erase(std::remove_if(d.mainboard.begin(), d.mainboard.end(), [&](const Card& c)
                                         {
                                             const std::string n = c.m_name.str();
                                             return n == "Stroke of Genius" || n == "Weather the Storm"
                                                 || ((n == "Crab Umbra" || n == "Staff of Domination"
                                                      || n == "Seedcradle Witch") && n != keep);
                                         }),
                          d.mainboard.end());
        CHECK_MESSAGE(std::string(DetectDecisionProvider(d).Name()) == "AccomplishedAlchemist", "keeping only ", keep);
    }
}
