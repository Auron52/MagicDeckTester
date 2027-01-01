// The complete cast orders the USER reviewed on 2026-12-31 for Kithkin, Merfolk, Minotaur, Zombies, Bruna, Walls,
// Worldfire, Mill and Maze's End.
// The USER's answers, verbatim: docs/design/reviewed-orders-checkpoint-2026-12-31.md.
//
// Every card has its own position (USER: "Each should be on its own line so we don't break ties in a completely
// arbitrary manner like hand position"). The only moves off that list are the named exceptions below, each one the
// USER's; there is no general "cast it earlier when that pays" rule.
//
// Ranks are 100 + 2 * position. The odd rank just after a card is its Aether Vial put: a put follows its creature's
// position, and a cast goes before a put on a tie (USER, Kithkin).
#include "DecisionProviders.h"

#include "../cards/CardDatabase.h"
#include "../core/EnvFlags.h"
#include "../core/SpellEffects.h"
#include "HeuristicArm.h"
#include "ManaPayment.h"
#include "ReviewedCastOrder.h"
#include "TurnSolver.h"

#include <algorithm>
#include <array>
#include <vector>

namespace
{
bool IsZombie(const Card& c)
{
    static const auto id = SubtypeRegistry::Instance().Id("Zombie");
    return c.m_subtypes.HasId(id);
}

constexpr int RankAt(int position) { return 100 + 2 * position; }

template <std::size_t N>
int ReviewedRank(const GameState& s, const CardDefinition& def, const std::array<const char*, N>& order,
                 const DeckProvider& prov)
{
    const int pos = ReviewedCardPosition(def.card.m_name.str(), order);
    return pos ? RankAt(pos) : 300 + prov.DeckProvider::CastOrderRank(s, def);
}

int PutAfterCast(const Action& a, int rank) { return a.kind == Action::Kind::ActivateVial ? rank + 1 : rank; }

const Action& At(const std::vector<Action>& actions, const std::vector<int>& order, std::size_t p)
{ return actions[static_cast<std::size_t>(order[p])]; }

bool IsHandCast(const Action& a, const char* name)
{ return a.kind == Action::Kind::CastFromHand && a.card_name.str() == name; }

const CardDefinition* DefOf(const Action& a)
{ return a.def ? a.def : CardDatabase::Instance().LookupInterned(a.card_name); }

// Position in `order` of the first action `pred` accepts, or -1.
template <class Pred>
int FindAt(const std::vector<Action>& actions, const std::vector<int>& order, Pred pred)
{
    for (std::size_t p = 0; p < order.size(); ++p)
    { if (pred(At(actions, order, p))) { return static_cast<int>(p); } }
    return -1;
}

// Move the entry at `from` so it lands directly before the entry now at `to`.
void MoveBefore(std::vector<int>& order, int from, int to)
{
    if (from == to) { return; }
    const int moved = order[static_cast<std::size_t>(from)];
    order.erase(order.begin() + from);
    order.insert(order.begin() + (from < to ? to - 1 : to), moved);
}
}   // namespace

// ---- Kithkin -------------------------------------------------------------------------------------------------------
// Figure of Destiny's levels and the other activations run after the casts (USER: "at the end of the list").
static bool KithkinFullOrderOn()
{
    static const bool on = EnvOn("MTG_KITHKIN_FULL_ORDER", true); // DEFAULT ON after the 2026-12-31 1000/500 holdout; =0 restores the prior order
    return heurarm::Flag(heurarm::KITHKIN_FULL_ORDER, on);
}

int KithkinProvider::CastOrderRank(const GameState& s, const CardDefinition& def) const
{
    if (!KithkinFullOrderOn()) { return DeckProvider::CastOrderRank(s, def); }
    static constexpr std::array<const char*, 11> order = {
        "Aether Vial",
        "Metallic Mimic",
        "Goldmeadow Stalwart",
        "Figure of Destiny",
        "Militia's Pride",
        "Cenn's Heir",
        "Knight of Meadowgrain",
        "Wizened Cenn",
        "Adaptive Automaton",
        "Kinsbaile Borderguard",
        "Unexpectedly Absent"
    };
    return ReviewedRank(s, def, order, *this);
}
int KithkinProvider::CastOrderActionRank(const GameState&, const Action& a, int rank) const
{ return KithkinFullOrderOn() ? PutAfterCast(a, rank) : rank; }
bool KithkinProvider::CastOrderTotalByName() const { return KithkinFullOrderOn(); }
bool KithkinProvider::OrderOpaqueCastsByRank() const { return KithkinFullOrderOn(); }
int  KithkinProvider::LandDropCastOrderRank() const { return KithkinFullOrderOn() ? 0 : -1; }

// ---- Merfolk -------------------------------------------------------------------------------------------------------
// Replaces MTG_MERFOLK_CAST_ORDER's two positions (Silvergill Adept first, Phantasmal Image last) when ON.
static bool MerfolkCastOrderEnabled()
{
    static const bool on = EnvOn("MTG_MERFOLK_CAST_ORDER", true); // DEFAULT ON; =0 -> generic cast order
    return on;
}
static bool MerfolkFullOrderOn()
{
    static const bool on = EnvOn("MTG_MERFOLK_FULL_ORDER", true); // DEFAULT ON after the 2026-12-31 1000/500 holdout; =0 restores the prior order
    return heurarm::Flag(heurarm::MERFOLK_FULL_ORDER, on);
}

int MerfolkProvider::CastOrderRank(const GameState& s, const CardDefinition& def) const
{
    if (MerfolkFullOrderOn())
    {
        static constexpr std::array<const char*, 12> order = {
            "Aether Vial",
            "Silvergill Adept",
            "Spreading Seas",
            "Cosi's Trickster",
            "Kumena's Speaker",
            "Tide Shaper",
            "Vodalian Hexcatcher",
            "Lord of Atlantis",
            "Master of the Pearl Trident",
            "Merfolk Mistbinder",
            "Phantasmal Image",
            "Sink into Stupor"
        };
        return ReviewedRank(s, def, order, *this);
    }
    // Silvergill must see another Merfolk still in hand for its reveal cost.
    // A lord cast earlier in the same plan is then a live Image copy target.
    if (MerfolkCastOrderEnabled() && def.card.m_name == "Silvergill Adept") { return 0; }
    if (MerfolkCastOrderEnabled() && def.card.m_name == "Phantasmal Image") { return 1000; }
    return DeckProvider::CastOrderRank(s, def);
}
int MerfolkProvider::CastOrderActionRank(const GameState&, const Action& a, int rank) const
{ return MerfolkFullOrderOn() ? PutAfterCast(a, rank) : rank; }
bool MerfolkProvider::CastOrderTotalByName() const { return MerfolkFullOrderOn(); }
bool MerfolkProvider::OrderOpaqueCastsByRank() const
{
    // Silvergill and Spreading Seas draw, making their sets order-opaque.
    // The same Image-last order must govern those sets too.
    return MerfolkFullOrderOn() || MerfolkCastOrderEnabled();
}
int  MerfolkProvider::LandDropCastOrderRank() const { return MerfolkFullOrderOn() ? 0 : -1; }

// ---- Minotaur ------------------------------------------------------------------------------------------------------
static bool MinotaurFullOrderOn()
{
    static const bool on = EnvOn("MTG_MINOTAUR_FULL_ORDER", true); // DEFAULT ON after the 2026-12-31 1000/500 holdout; =0 restores the prior order
    return heurarm::Flag(heurarm::MINOTAUR_FULL_ORDER, on);
}

int MinotaurProvider::CastOrderRank(const GameState& s, const CardDefinition& def) const
{
    if (!MinotaurFullOrderOn()) { return DeckProvider::CastOrderRank(s, def); }
    static constexpr std::array<const char*, 13> order = {
        "Ragemonger",
        "Sethron, Hurloon General",
        "Gnarled Scarhide",            // the creature face
        "Burning-Fist Minotaur",
        "Deathbellow Raider",
        "Slaughter-Priest of Mogis",
        "Rageblood Shaman",
        "Boros Reckoner",
        "Neheb, the Worthy",
        "Kragma Warcaller",
        "Fanatic of Mogis",
        "Gnarled Scarhide (Bestowed)", // position 12: CastOrderActionRank puts the bestowed cast here
        "Aether Vial"
    };
    return ReviewedRank(s, def, order, *this);
}
int MinotaurProvider::CastOrderActionRank(const GameState&, const Action& a, int rank) const
{
    if (!MinotaurFullOrderOn()) { return rank; }
    if (a.bestow) { return RankAt(12); }
    // A Ragemonger put goes before a Ragemonger cast: it makes that cast {B}{R} cheaper (regression game
    // minotaur d5 s2002 124). Every other tie is the cast first.
    if (a.kind == Action::Kind::ActivateVial && a.card_name.str() == "Ragemonger") { return rank - 1; }
    return PutAfterCast(a, rank);
}
bool MinotaurProvider::CastOrderTotalByName() const { return MinotaurFullOrderOn(); }
bool MinotaurProvider::OrderOpaqueCastsByRank() const { return MinotaurFullOrderOn(); }
int  MinotaurProvider::LandDropCastOrderRank() const { return MinotaurFullOrderOn() ? 0 : -1; }

void MinotaurProvider::ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                                        std::vector<int>& order) const
{
    if (!MinotaurFullOrderOn()) { return; }
    // USER: "Sethron first when fully payable". Ragemonger then enters under Sethron and brings a 2/3 token.
    const int sethron    = FindAt(actions, order, [](const Action& a) { return IsHandCast(a, "Sethron, Hurloon General"); });
    const int ragemonger = FindAt(actions, order, [](const Action& a) { return a.card_name.str() == "Ragemonger"; });
    if (sethron < 0 || ragemonger < 0 || sethron < ragemonger) { return; }
    std::vector<int> trial = order;
    MoveBefore(trial, sethron, ragemonger);
    if (TurnSolver::OrderPaysSequentially(s, actions, trial)) { order.swap(trial); }
}

// ---- Zombies -------------------------------------------------------------------------------------------------------
static bool ZombiesFullOrderOn()
{
    static const bool on = EnvOn("MTG_ZOMBIES_FULL_ORDER", true); // DEFAULT ON after the 2026-12-31 1000/500 holdout; =0 restores the prior order
    return heurarm::Flag(heurarm::ZOMBIES_FULL_ORDER, on);
}

int ZombiesProvider::CastOrderRank(const GameState& s, const CardDefinition& def) const
{
    if (!ZombiesFullOrderOn()) { return DeckProvider::CastOrderRank(s, def); }
    static constexpr std::array<const char*, 13> order = {
        "Dark Ritual",
        "Culling the Weak",
        "Undead Warchief",
        "Blood Scrivener",
        "Dread Wanderer",
        "Diregraf Ghoul",
        "Death Baron",
        "Lord of the Undead",
        "Cemetery Reaper",
        "Lord of the Accursed",
        "Gravecrawler",
        "Gray Merchant of Asphodel",
        "Fleshbag Marauder"
    };
    return ReviewedRank(s, def, order, *this);
}
bool ZombiesProvider::CastOrderTotalByName() const { return ZombiesFullOrderOn(); }
bool ZombiesProvider::OrderOpaqueCastsByRank() const { return ZombiesFullOrderOn(); }
int  ZombiesProvider::LandDropCastOrderRank() const { return ZombiesFullOrderOn() ? 0 : -1; }

// Fleshbag's searched sacrifice (Action::chosen_x, a battlefield card number) is a body with no black pip: it costs
// Gray Merchant nothing, and Fleshbag itself stays to add its own devotion.
static bool FleshbagKeepsOurDevotion(const GameState& s, const Action& fleshbag)
{
    if (fleshbag.chosen_x <= 0) { return false; }   // 0 = Fleshbag itself, negative = a creature cast this turn
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.card.m_number != fleshbag.chosen_x) { continue; }
        return p.is_token || ManaCostDevotionPips(p.card.m_mana_cost, 4u) == 0;
    }
    return false;
}

void ZombiesProvider::ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                                       std::vector<int>& order) const
{
    if (!ZombiesFullOrderOn() || order.size() < 2) { return; }
    // 1. Culling's selected victim is a creature cast this turn: cast that creature first ("early casts for culling
    //    fuel if needed").
    const int culling = FindAt(actions, order, [](const Action& a) { return IsHandCast(a, "Culling the Weak"); });
    if (culling >= 0)
    {
        const std::string fodder = At(actions, order, static_cast<std::size_t>(culling)).trick_hand_target;
        const int body = fodder.empty() ? -1
            : FindAt(actions, order, [&](const Action& a) { return IsHandCast(a, fodder.c_str()); });
        if (body > culling) { MoveBefore(order, body, culling); }
    }
    // 2. Fleshbag before Gray Merchant only when the sacrifice keeps our other devotion and Fleshbag survives.
    const int fleshbag = FindAt(actions, order, [](const Action& a) { return IsHandCast(a, "Fleshbag Marauder"); });
    const int merchant = FindAt(actions, order, [](const Action& a)
                                { return IsHandCast(a, "Gray Merchant of Asphodel"); });
    if (merchant >= 0 && fleshbag > merchant
        && FleshbagKeepsOurDevotion(s, At(actions, order, static_cast<std::size_t>(fleshbag))))
    { MoveBefore(order, fleshbag, merchant); }
    // 3. A graveyard Gravecrawler needs a Zombie: with none out, it follows the first Zombie this line casts.
    const bool zombie_out = std::any_of(s.battlefield.begin(), s.battlefield.end(), [&](const Permanent& p)
    { return p.controller_index == s.active_player_index && IsZombie(p.card); });
    if (zombie_out) { return; }
    auto from_graveyard = [](const Action& a)
    { return a.kind == Action::Kind::CastFromGraveyard && a.card_name.str() == "Gravecrawler"; };
    const int crawler = FindAt(actions, order, from_graveyard);
    const int first_zombie = FindAt(actions, order, [&](const Action& a)
    {
        const CardDefinition* d = DefOf(a);
        return !from_graveyard(a) && d != nullptr && IsZombie(d->card);
    });
    if (crawler >= 0 && first_zombie > crawler) { MoveBefore(order, first_zombie, crawler); }
}

// ---- Bruna ---------------------------------------------------------------------------------------------------------
bool BrunaProvider::FullOrderOn()
{
    static const bool on = EnvOn("MTG_BRUNA_FULL_ORDER", true); // DEFAULT ON after the 2026-12-31 1000/500 holdout; =0 restores the prior order
    return heurarm::Flag(heurarm::BRUNA_FULL_ORDER, on);
}

// The first Lightning Greaves goes before the mana creatures; a second or third copy goes after them (USER).
static constexpr int kBrunaExtraGreaves = 8;

int BrunaProvider::FullOrderRank(const GameState& s, const CardDefinition& def) const
{
    static constexpr std::array<const char*, 26> order = {
        "Wild Growth",
        "Sol Ring",
        "Lightning Greaves",
        "Birds of Paradise",
        "Avacyn's Pilgrim",
        "Somberwald Sage",
        "Troyan, Gutsy Explorer",
        "Lightning Greaves (second or third copy)",
        "Glittering Wish",
        "Open the Armory",
        "Auroral Procession",
        "Reborn Hope",
        "Mother of Runes",
        "Bruna, Light of Alabaster",
        "Linvala, Shield of Sea Gate",
        "Vexing Shusher",
        "Arcanum Wings",
        "Prodigious Growth",
        "Mythic Proportions",
        "Eldrazi Conscription",
        "Indrik Umbra",
        "Almost Perfect",
        "Unflinching Courage",
        "Steel of the Godhead",
        "Detention Sphere",
        "Colossification"
    };
    if (def.card.m_name == "Lightning Greaves"
        && std::any_of(s.battlefield.begin(), s.battlefield.end(), [&](const Permanent& p)
           { return p.controller_index == s.active_player_index && p.card.m_name == "Lightning Greaves"; }))
    { return RankAt(kBrunaExtraGreaves); }
    return ReviewedRank(s, def, order, *this);
}
bool BrunaProvider::CastOrderTotalByName() const { return FullOrderOn(); }
bool BrunaProvider::OrderOpaqueCastsByRank() const { return FullOrderOn(); }
int  BrunaProvider::LandDropCastOrderRank() const { return FullOrderOn() ? 0 : -1; }

void BrunaProvider::ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                                     std::vector<int>& order) const
{
    if (!FullOrderOn()) { return; }
    // Targeting rule, not a preference: an Aura cannot be cast onto a creature Greaves shrouds (CR 303.4a, 702.18a).
    // When this line moves that Greaves to a creature another of its Auras enchants, the only legal sequence is the
    // destination's Aura, the move, then this Aura. The ranked order would cast Arcanum Wings first and lose it.
    for (const Action& equip : actions)
    {
        if (equip.kind != Action::Kind::Equip) { continue; }
        const int destination = equip.sac_victim_id;
        const auto greaves = std::find_if(s.battlefield.begin(), s.battlefield.end(), [&](const Permanent& p)
            { return p.card.m_number == equip.sac_source_id && p.card.m_name == "Lightning Greaves"; });
        if (greaves == s.battlefield.end() || greaves->equipped_to <= 0 || greaves->equipped_to == destination) { continue; }
        const auto enchants = [&](int i, int host)
        {
            const Action& a = actions[static_cast<std::size_t>(i)];
            return a.kind == Action::Kind::CastFromHand && a.enchant_target == host;
        };
        const auto last = std::find_if(order.rbegin(), order.rend(), [&](int i) { return enchants(i, destination); });
        if (last == order.rend()) { continue; }
        std::stable_partition(order.begin(), last.base(), [&](int i) { return !enchants(i, greaves->equipped_to); });
    }
    // Two or more Greaves in one line: only the first keeps the early slot.
    std::vector<int> kept, extra;
    bool seen = false;
    for (int i : order)
    {
        const bool greaves = IsHandCast(actions[static_cast<std::size_t>(i)], "Lightning Greaves");
        (greaves && seen ? extra : kept).push_back(i);
        seen |= greaves;
    }
    if (extra.empty()) { return; }
    auto slot = std::find_if(kept.begin(), kept.end(), [&](int i)
    {
        const Action& a = actions[static_cast<std::size_t>(i)];
        const CardDefinition* d = DefOf(a);
        return d != nullptr && d->card.m_name != "Lightning Greaves" && CastOrderRank(s, *d) > RankAt(kBrunaExtraGreaves);
    });
    kept.insert(slot, extra.begin(), extra.end());
    order.swap(kept);
}

// ---- Walls ---------------------------------------------------------------------------------------------------------
static bool WallsFullOrderOn()
{
    static const bool on = EnvOn("MTG_WALLS_FULL_ORDER", true); // DEFAULT ON (USER order of 2027-01-01)
    return heurarm::Flag(heurarm::WALLS_FULL_ORDER, on);
}

// The USER, 2027-01-01: every green defender after the others, Overgrown Battlement last of them (its mana is green only,
// and each defender before it raises a ready one); "Zenith last unless Zenith is searching Arcades"; "we take the arcades GSZ
// late only if we cannot afford it early"; Birds of Paradise last: "We have no haste, so it cannot tap for mana. It may as
// well go last because it doesn't help Overgrown Battlement, but can be played by it."
int WallsProvider::CastOrderRank(const GameState& s, const CardDefinition& def) const
{
    if (!WallsFullOrderOn()) { return DeckProvider::CastOrderRank(s, def); }
    static constexpr std::array<const char*, 12> order = {
        "Arcades, the Strategist",
        "Shield Sphere",
        "Perimeter Captain",
        "Wall of Omens",
        "Wall of Denial",
        "Jaddi Offshoot",
        "Wall of Blossoms",
        "Tree of Redemption",
        "Overgrown Battlement",
        "Green Sun's Zenith",
        "Assault Formation",
        "Birds of Paradise"
    };
    return ReviewedRank(s, def, order, *this);
}
// A Zenith that fetches Arcades takes Arcades' slot, directly after a cast Arcades.
static bool ZenithForArcades(const Action& a)
{ return IsHandCast(a, "Green Sun's Zenith") && a.tutor_target.str() == "Arcades, the Strategist"; }

int WallsProvider::CastOrderActionRank(const GameState& s, const Action& a, int rank) const
{
    if (!WallsFullOrderOn() || !ZenithForArcades(a)) { return rank; }
    static const CardDefinition* const arcades = CardDatabase::Instance().Lookup("Arcades, the Strategist");
    return arcades != nullptr ? CastOrderRank(s, *arcades) + 1 : rank;
}
bool WallsProvider::CastOrderTotalByName() const { return WallsFullOrderOn(); }
bool WallsProvider::OrderOpaqueCastsByRank() const { return WallsFullOrderOn(); }
int  WallsProvider::LandDropCastOrderRank() const { return WallsFullOrderOn() ? 0 : -1; }

void WallsProvider::ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                                     std::vector<int>& order) const
{
    if (!WallsFullOrderOn() || order.size() < 2) { return; }
    auto zenith = [](const Action& a) { return ZenithForArcades(a); };
    auto arcades = [](const Action& a) { return IsHandCast(a, "Arcades, the Strategist"); };
    auto cheap_defender = [](const Action& a)   // the defenders with no enter-draw: a draw opens a breakpoint
    {
        const CardDefinition* d = DefOf(a);
        return a.kind == Action::Kind::CastFromHand && d != nullptr && d->card.IsCreature()
            && a.card_name.str() != "Birds of Paradise" && a.card_name.str() != "Arcades, the Strategist"
            && a.card_name.str() != "Wall of Blossoms" && a.card_name.str() != "Wall of Omens";
    };
    auto defender = [&](const Action& a)
    { return cheap_defender(a) || IsHandCast(a, "Wall of Blossoms") || IsHandCast(a, "Wall of Omens"); };
    const bool anchors = FindAt(actions, order, zenith) >= 0 || FindAt(actions, order, arcades) >= 0;
    if (!anchors || FindAt(actions, order, defender) < 0) { return; }
    // The board's mana covers the whole line as it stands, so no defender has to fund anything: skip the walk below,
    // which plays the line out on a scratch board (a quarter of the deck's instructions when asked of every line).
    if (AvailableManaPool(s).CanPay(LineCastCostTotal(actions))) { return; }
    // What each defender's entry adds: one green per Battlement that can tap. None: a new order cannot pay more.
    const Permanent* battlement = nullptr;
    int battlements = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.tapped || p.def_absent
            || !CanTapNow(p, s.battlefield)) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.mana_per_creature_keyword >= 0) { battlement = &p; ++battlements; }
    }
    if (battlements == 0) { return; }
    const ManaPool now = AvailableManaPool(s);
    const ManaPool rest = battlements == 1 ? AvailableManaPool(s, battlement) : now;
    const int output_now = now.Total() - rest.Total();
    // Does `o` pay for the whole line? Two sums settle most orders without the walk:
    //   NO  when some prefix costs more than every source at its output by then;
    //   YES when, with one Battlement, the other sources cover all but the last cast and that cast's non-green pips,
    //       and the Battlement, tapped last, covers the rest.
    auto pays = [&](const std::vector<int>& o)
    {
        ManaCost before;
        int entered = 0;
        std::size_t last = 0;
        for (std::size_t p = 0; p < o.size(); ++p) { if (At(actions, o, p).cost.ManaValue() > 0) { last = p; } }
        for (std::size_t p = 0; p <= last; ++p)
        {
            const Action& a = At(actions, o, p);
            const ManaCost through = AddManaCosts(before, a.cost);
            ManaPool most = now;
            most.Add(Color::Green, battlements * entered);
            if (!most.CanPay(through)) { return false; }
            if (p == last && battlements == 1)
            {
                ManaCost held = before;
                held.white += a.cost.white; held.blue += a.cost.blue; held.black += a.cost.black; held.red += a.cost.red;
                ManaPool grown = rest;
                grown.Add(Color::Green, output_now + entered);
                if (rest.CanPay(held) && grown.CanPay(through)) { return true; }
            }
            before = through;
            entered += defender(a) ? 1 : 0;
        }
        return TurnSolver::OrderPaysSequentially(s, actions, o);
    };
    if (pays(order)) { return; }
    // The USER's exceptions, each only when the order so far cannot pay the whole line:
    // 1. a Zenith for Arcades waits until every defender has entered;
    if (const int at = FindAt(actions, order, zenith); at >= 0)
    {
        std::vector<int> trial = order;
        int end = at + 1;
        for (int p = at + 1; p < static_cast<int>(trial.size()); ++p)
        { if (defender(At(actions, trial, static_cast<std::size_t>(p)))) { end = p + 1; } }
        MoveBefore(trial, at, end);
        if (pays(trial)) { order.swap(trial); return; }
    }
    // 2. the selected non-drawing defenders go ahead of a cast Arcades, in their own order, the fewest that pay.
    auto fund = [&](auto anchor)
    {
        std::vector<int> trial = order;
        int at = FindAt(actions, trial, anchor);
        if (at < 0) { return false; }
        for (int p = at + 1; p < static_cast<int>(trial.size()); ++p)
        {
            if (!cheap_defender(At(actions, trial, static_cast<std::size_t>(p)))) { continue; }
            MoveBefore(trial, p, at++);
            if (pays(trial)) { order.swap(trial); return true; }
        }
        return false;
    };
    fund(arcades);
}

// ---- Worldfire -----------------------------------------------------------------------------------------------------
static bool WorldfireFullOrderOn()
{
    static const bool on = EnvOn("MTG_WORLDFIRE_FULL_ORDER", true);
    // DEFAULT ON (the USER's order). Level with the old order when the search cannot see the library (MTG_NC_SEARCH=1,
    // 9,000 pairs: 1,662 faster / 1,622 slower, -0.010 turns, se 0.013); +0.04 turns in clairvoyant play, where the
    // old order picked tutor-first or draw-first per game off the known top cards. =0 restores it.
    return heurarm::Flag(heurarm::WORLDFIRE_FULL_ORDER, on);
}

// Does tutoring a piece and drawing it at once (a draw spell in hand) let Worldfire go off THIS turn? One piece may be
// missing: Worldfire, the suspended threat, or the mana (an Irencrag Feat nets three for four). The tutor and the draw
// cost one mana each, and a Rift Bolt suspend one more. The mana is OffersSuspend's own count.
static bool WorldfireGoesOffOnTutoredDraw(const GameState& s)
{
    const int me = s.active_player_index;
    const Player& pl = s.players[static_cast<std::size_t>(me)];
    auto is_threat = [](const CardDefinition& d) { return d.params.suspend_time_counters > 0 && d.params.sac_for_mana_amount == 0; };
    bool worldfire = false, threat = false, pending = false, draw = false, land = false;
    int mana = LooseManaCeiling(s, me);
    for (const Card& c : pl.hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || c.m_is_staged) { continue; }
        const std::string& n = d->card.m_name.str();
        worldfire |= d->params.exile_all_permanents_hands_graveyards;
        threat    |= is_threat(*d) && !d->card.IsCreature();   // a Halberdier suspended now arrives four turns later
        draw      |= n == "Brainstorm" || n == "Ponder" || n == "Preordain" || n == "Overmaster";
        land      |= d->card.IsLand();
        if (d->params.ritual_floating_mana > 0)
        { mana += std::max(0, d->params.ritual_floating_mana - d->card.m_mana_cost.ManaValue()); }
    }
    for (const SuspendedCard& sc : pl.suspended_cards)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(sc.card);
        pending |= sc.arrive_turn >= 0 && d != nullptr && is_threat(*d);
    }
    if (!draw || (!worldfire && !threat && !pending)) { return false; }
    if (land && pl.lands_played_this_turn == 0) { ++mana; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr) { mana += d->params.sac_for_mana_amount; }
    }
    mana -= 2;
    const int need = 9 + (pending ? 0 : 1);
    if (mana >= need) { return true; }
    return worldfire && (threat || pending) && mana >= 4 && mana + 3 >= need;
}

// Position 7 (Mystical Tutor) and 8 (Personal Tutor), after the draws, when this turn is not the go-off turn.
static constexpr int kWorldfireLateTutors = 6;

int WorldfireProvider::CastOrderRank(const GameState& s, const CardDefinition& def) const
{
    if (!WorldfireFullOrderOn()) { return DeckProvider::CastOrderRank(s, def); }
    static constexpr std::array<const char*, 14> order = {
        "Mystical Tutor",
        "Personal Tutor",
        "Brainstorm",
        "Ponder",
        "Preordain",
        "Overmaster",
        "Mystical Tutor (setting up next turn)",
        "Personal Tutor (setting up next turn)",
        "Seething Song",
        "Irencrag Feat",
        "Worldfire",
        "Rift Bolt",
        "Keldon Halberdier",
        "Memory Lapse"
    };
    // USER: "a line going off this turn would prefer to draw the tutored card immediately"; "if drawing to set up next
    // turn you very well might want to ponder on a clean top 3".
    const int pos = ReviewedCardPosition(def.card.m_name.str(), order);
    if ((pos == 1 || pos == 2) && !WorldfireGoesOffOnTutoredDraw(s))
    { return RankAt(kWorldfireLateTutors + pos); }
    return ReviewedRank(s, def, order, *this);
}
int WorldfireProvider::CastOrderRankLatest(const GameState& s, const CardDefinition& def) const
{
    // A tutor stays castable after a draw spell even when its preferred slot is before it.
    if (WorldfireFullOrderOn() && def.card.m_name == "Mystical Tutor") { return RankAt(kWorldfireLateTutors + 1); }
    if (WorldfireFullOrderOn() && def.card.m_name == "Personal Tutor") { return RankAt(kWorldfireLateTutors + 2); }
    return CastOrderRank(s, def);
}
bool WorldfireProvider::CastOrderTotalByName() const { return WorldfireFullOrderOn(); }
bool WorldfireProvider::OrderOpaqueCastsByRank() const { return WorldfireFullOrderOn(); }

// ---- Cantrips ------------------------------------------------------------------------------------------------------
// The USER's answers: docs/design/cast-order-drafts-cantrips-pw-triple.md (2026-12-27). Payoffs, the free cantrips, the
// put-back cantrip, the spells that clear what it put back, Bolt, then Portent (its draw waits for the next upkeep).
static bool CantripsFullOrderOn()
{
    static const bool on = EnvOn("MTG_CANTRIPS_FULL_ORDER", false);
    return heurarm::Flag(heurarm::CANTRIPS_FULL_ORDER, on);
}

int CantripsProvider::CastOrderRank(const GameState& s, const CardDefinition& def) const
{
    if (!CantripsFullOrderOn()) { return DeckProvider::CastOrderRank(s, def); }
    static constexpr std::array<const char*, 12> order = {
        "Guttersnipe",
        "Talrand, Sky Summoner",
        "Fiery Inscription",
        "Manamorphose",
        "Gitaxian Probe",
        "Brainstorm",
        "Preordain",
        "Ponder",
        "Sleight of Hand",
        "Opt",
        "Lightning Bolt",
        "Portent"
    };
    return ReviewedRank(s, def, order, *this);
}
bool CantripsProvider::CastOrderTotalByName() const { return CantripsFullOrderOn(); }
bool CantripsProvider::OrderOpaqueCastsByRank() const { return CantripsFullOrderOn(); }

// ---- Mill ----------------------------------------------------------------------------------------------------------
// The land drop goes after a Crab that is payable without it: the search's own land position (Plan::land_slot) covers
// that, so no fixed land rank is declared.
static bool MillFullOrderOn()
{
    static const bool on = EnvOn("MTG_MILL_FULL_ORDER", true); // DEFAULT ON after the 2026-12-31 1000/500 holdout; =0 restores the prior order
    return heurarm::Flag(heurarm::MILL_FULL_ORDER, on);
}

int MillProvider::CastOrderRank(const GameState& s, const CardDefinition& def) const
{
    if (!MillFullOrderOn()) { return DeckProvider::CastOrderRank(s, def); }
    static constexpr std::array<const char*, 11> order = {
        "Ruin Crab",
        "Hedron Crab",
        "Glimpse the Unthinkable",
        "Fractured Sanity",
        "Archive Trap",
        "Visions of Beyond",
        "Surgical Extraction",
        "Tasha's Hideous Laughter",
        "Fatal Push",
        "Drown in the Loch",
        "Counterspell"
    };
    return ReviewedRank(s, def, order, *this);
}
bool MillProvider::CastOrderTotalByName() const { return MillFullOrderOn(); }
bool MillProvider::OrderOpaqueCastsByRank() const { return MillFullOrderOn(); }

// ---- Maze's End ----------------------------------------------------------------------------------------------------
// USER: the land drop "preferably after Guild Summit for the extra draw, but can be moved earlier to pay costs"; "should play
// lands after Guild Summit when possible". LandEntrySpotsRule: the land right after Summit when the casts pay that way,
// preferred on a tie, with land-first still searched.
// USER, 2027-01-01, on Amulet of Vigor: "it can wait in the case where the land enters untapped", and "Amulet after Guild
// Summit is the more natural default order and then we could just switch them when required to pay". The switch is a line the
// search lists itself: Amulet, a land that enters tapped (and untaps), then the casts its mana pays for, Summit included
// (TurnSolver.cpp, untapper_first). Measured the same, game for game, as Amulet first with a wait (1500 std / 750 2HG).
static bool MazesEndFullOrderOn()
{
    static const bool on = EnvOn("MTG_MAZES_END_FULL_ORDER", true); // DEFAULT ON after the 2027-01-01 1500/750 holdout; =0 restores the prior order
    return heurarm::Flag(heurarm::MAZES_END_FULL_ORDER, on);
}

int MazesEndProvider::CastOrderRank(const GameState& s, const CardDefinition& def) const
{
    if (!MazesEndFullOrderOn()) { return DeckProvider::CastOrderRank(s, def); }
    static constexpr std::array<const char*, 8> order = {
        "Guild Summit",
        "Amulet of Vigor",
        "Exploration",
        "Sylvan Scrying",
        "Archdruid's Charm",
        "Burgeoning",
        "Manabond",
        "Gates Ablaze"
    };
    return ReviewedRank(s, def, order, *this);
}
bool MazesEndProvider::LandEntrySpotsRule(const GameState&) const { return MazesEndFullOrderOn(); }
bool MazesEndProvider::CastOrderTotalByName() const { return MazesEndFullOrderOn(); }
bool MazesEndProvider::OrderOpaqueCastsByRank() const { return MazesEndFullOrderOn(); }

// Would the land an Archdruid's Charm finds on this board be untapped as it enters, or untap at once? An Amulet of Vigor
// untaps any land. A Gond Gate does it for a Gate only. The find itself is picked as Charm resolves
// (Plan::tutor_choice), after the casts are ordered; TutorCandidates ranks Maze's End first while we hold none, a new
// Gate once we do, so holding one is what says that the find is a Gate.
static bool CharmLandEntersReady(const GameState& s)
{
    bool maze = false;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        if (d->params.untap_own_permanent_entering_tapped) { return true; }
        maze = maze || d->params.alt_win_distinct_named_count > 0;
    }
    for (const Card& c : s.players[static_cast<std::size_t>(s.active_player_index)].hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        maze = maze || (d != nullptr && d->params.alt_win_distinct_named_count > 0);
    }
    static const CardDefinition* const gate = CardDatabase::Instance().Lookup("Gond Gate");
    return maze && gate != nullptr && GateEntersUntappedByGond(s, *gate, s.active_player_index);
}

void MazesEndProvider::ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                                        std::vector<int>& order) const
{
    if (!MazesEndFullOrderOn()) { return; }
    // USER, 2027-01-01: Archdruid's Charm before Sylvan Scrying when its land "is going to be able to tap for mana": with an
    // Amulet of Vigor (on the battlefield, or cast earlier in this line), or a Gate found under a Gond Gate.
    const int scry  = FindAt(actions, order, [](const Action& a) { return IsHandCast(a, "Sylvan Scrying"); });
    const int charm = FindAt(actions, order, [](const Action& a) { return IsHandCast(a, "Archdruid's Charm"); });
    if (scry >= 0 && charm > scry)
    {
        const int amulet = FindAt(actions, order, [](const Action& a) { return IsHandCast(a, "Amulet of Vigor"); });
        const bool first = (amulet >= 0 && amulet < scry) || CharmLandEntersReady(s);
        if (first) { MoveBefore(order, charm, scry); }
    }
    // USER: Guild Summit then Exploration, "but also allow for the other if it isn't playable otherwise".
    const int summit      = FindAt(actions, order, [](const Action& a) { return IsHandCast(a, "Guild Summit"); });
    const int exploration = FindAt(actions, order, [](const Action& a) { return IsHandCast(a, "Exploration"); });
    if (summit < 0 || exploration < summit || TurnSolver::OrderPaysSequentially(s, actions, order)) { return; }
    std::vector<int> trial = order;
    MoveBefore(trial, exploration, summit);
    if (TurnSolver::OrderPaysSequentially(s, actions, trial)) { order.swap(trial); }
}
