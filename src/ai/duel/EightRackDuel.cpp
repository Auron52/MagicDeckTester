#include "EightRackDuel.h"
#include "../HeuristicArm.h"
#include "../../core/EnvFlags.h"
#include "../../core/SpellEffects.h"
#include <algorithm>
#include <cstddef>
// 8 Rack duel overrides (see EightRackDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* EightRackDuel::DuelName() const { return "EightRackDuel"; }

namespace eightrack
{
namespace
{
// THE PICK TABLES (8R-1; docs/design/analysis-8 Rack.md section 3.2 for the first five, duel-stage2-8rack.md section 4.1
// for the other four). One full list per opponent list of the combined set, one name per position, most wanted first.
// USER-owned ORDER (USER 2026-12-20: "full list, one item per position"); nothing here removes a pick.
const std::vector<std::vector<std::string>>& Tables()
{
    static const std::vector<std::vector<std::string>> t = {
        // 0 Enchanted Evening: Force of Vigor is its only free answer to The Rack / Bridge / Affliction.
        { "Force of Vigor", "Enchanted Evening", "Opalescence", "Calming Verse", "Oblivion Ring", "Parallax Wave",
          "Idyllic Tutor", "Sterling Grove", "Enchantress's Presence", "Utopia Sprawl", "Wild Growth", "Exploration" },
        // 1 Stompy Surprise: the cheapest routes to a lethal or Bridge-breaking creature first; Terastodon kills Bridge.
        { "Natural Order", "Craterhoof Behemoth", "Terastodon", "Elvish Archdruid", "Priest of Titania", "Worldly Tutor",
          "Call of the Wild", "Turntimber Symbiosis", "Ghalta, Stampede Tyrant", "Hornet Queen", "World War Hulk",
          "Worldspine Wurm", "Elderscale Wurm", "Apex Altisaur", "Vaultborn Tyrant", "Sol Ring", "Llanowar Elves",
          "Fyndhorn Elves", "Elvish Mystic" },
        // 2 Merfolk: lords, then Vial (E2 moves it first early), then Sink into Stupor (its only answer to Bridge).
        { "Master of the Pearl Trident", "Lord of Atlantis", "Merfolk Mistbinder", "Aether Vial", "Sink into Stupor",
          "Spreading Seas", "Phantasmal Image", "Vodalian Hexcatcher", "Kumena's Speaker", "Silvergill Adept",
          "Tide Shaper", "Cosi's Trickster" },
        // 3 Unpredictable Cyclone: the engine and its tutor; the Eldrazi are blanks in hand (Cyclone casts them from the
        // library), so last -- but a blank also blocks 1 Rack damage, which is why the pick stays SEARCHED.
        { "Unpredictable Cyclone", "Long-Term Plans", "Curator of Mysteries", "Street Wraith", "Remand", "Seething Song",
          "Toxic Deluge", "Brainsurge", "Brainstorm", "Ponder", "Ulamog, the Ceaseless Hunger", "Ulamog, the Infinite Gyre",
          "Emrakul, the Aeons Torn" },
        // 4 Midrange Burn: the repeating damage first; E3 moves Price of Progress to third against our nonbasics.
        { "Grim Lavamancer", "Chandra, Torch of Defiance", "Fireblast", "Skewer the Critics", "Lightning Bolt",
          "Chain Lightning", "Rift Bolt", "Price of Progress", "Searing Blaze", "Light Up the Stage", "Magma Jet",
          "Chandra's Incinerator", "Monastery Swiftspear" },
        // 5 Delver Counterspell: the counters that stop our lock pieces (Cryptic also bounces one; Sublime Epiphany bounces
        // one and counters a Rack trigger / Liliana activation), then the clock (E4 moves Delver first early).
        { "Cryptic Command", "Counterspell", "Sublime Epiphany", "Delver of Secrets", "Torrential Gearhulk",
          "Memory Lapse", "Dismiss", "Fact or Fiction", "Baral, Chief of Compliance", "Spell Pierce",
          "Sapphire Medallion" },
        // 6 Dragonstorm: the two kills (Dragonstorm, Apex of Power), the free mana, the rituals, then the hard-cast dragons
        // (Bridge holds a 4-power flyer while our hand is 3 or less).
        { "Dragonstorm", "Apex of Power", "Lotus Bloom", "Seething Song", "Ruby Medallion", "Irencrag Feat",
          "Desperate Ritual", "Pyretic Ritual", "Rite of Flame", "Scourge of Valkas", "Utvara Hellkite",
          "Dragonlord Kolaghan", "Lathliss, Dragon Queen", "Karrthus, Tyrant of Jund" },
        // 7 Mill: the landfall engines, the big mills, then the counters and the rest.
        { "Ruin Crab", "Hedron Crab", "Tasha's Hideous Laughter", "Fractured Sanity", "Drown in the Loch", "Counterspell",
          "Archive Trap", "Glimpse the Unthinkable", "Visions of Beyond", "Fatal Push", "Surgical Extraction" },
        // 8 White Knights: tokens created ATTACKING are not declared, so Bridge never stops them (CR 508.4): Adeline and
        // Hero first; Unexpectedly Absent is its only answer to Bridge / The Rack / Liliana; E2 moves Vial first early.
        { "Adeline, Resplendent Cathar", "Hero of Bladehold", "Unexpectedly Absent", "Silverblade Paladin",
          "Knight Exemplar", "Benalish Marshal", "Aether Vial", "Basri, Tomorrow's Champion", "Swords to Plowshares",
          "Accorder Paladin", "Worthy Knight", "Kinsbaile Cavalier", "Dauntless Bodyguard", "Venerable Knight",
          "Sol Ring" },
    };
    return t;
}
std::string Plain(const std::string& n)
{
    if (n.size() > 6 && n.compare(n.size() - 6, 6, " (opp)") == 0) { return n.substr(0, n.size() - 6); }
    return n;
}
int Pos(const std::vector<std::string>& table, const std::string& name)
{
    const auto it = std::find(table.begin(), table.end(), Plain(name));
    return it == table.end() ? -1 : static_cast<int>(it - table.begin());
}
int LandsOf(const GameState& s, int who)
{
    int n = 0;
    for (const Permanent& q : s.battlefield) { if (q.controller_index == who && q.card.IsLand()) { ++n; } }
    return n;
}
int NonbasicLandsOf(const GameState& s, int who)
{
    int n = 0;
    for (const Permanent& q : s.battlefield)
    { if (q.controller_index == who && q.card.IsLand() && !IsBasicLandCard(q.card)) { ++n; } }
    return n;
}
}  // namespace

const std::vector<std::string>& PickTable(int t)
{
    static const std::vector<std::string> none;
    const auto& all = Tables();
    return (t >= 0 && t < static_cast<int>(all.size())) ? all[static_cast<std::size_t>(t)] : none;
}

int OrderPicksByTable(const GameState& s, int target, const std::vector<std::pair<std::string, int>>& opp_decklist,
                      std::vector<std::string>& names)
{
    // The table: the one holding the most names of the opponent's public list (ties: the lower index); without a list,
    // the one holding the most of the candidate names themselves.
    const auto& all = Tables();
    int best = -1, best_n = 0;
    for (std::size_t t = 0; t < all.size(); ++t)
    {
        int n = 0;
        if (!opp_decklist.empty()) { for (const auto& [nm, copies] : opp_decklist) { if (Pos(all[t], nm) >= 0) { ++n; } } }
        else { for (const std::string& nm : names) { if (Pos(all[t], nm) >= 0) { ++n; } } }
        if (n > best_n) { best = static_cast<int>(t); best_n = n; }
    }
    if (best < 0) { return -1; }
    // Each name's rank: its table position (doubled, so an exception can sit between two positions), the exceptions
    // applied, then every name the table does not hold after all of them, in its incoming order.
    const std::vector<std::string>& table = all[static_cast<std::size_t>(best)];
    const int caster = 1 - target;
    const bool early = target >= 0 && target <= 1 && LandsOf(s, target) <= 1;
    const bool nonbasics = caster >= 0 && caster <= 1 && NonbasicLandsOf(s, caster) >= 2;
    const int big = 4 * static_cast<int>(table.size() + names.size()) + 8;
    auto rank = [&](const std::string& nm, int incoming) -> int
    {
        const std::string p = Plain(nm);
        if (early && (p == "Aether Vial" || p == "Delver of Secrets")) { return -1; }   // E2 / E4
        if (nonbasics && p == "Price of Progress") { return 2 * 2 - 1; }                // E3: between #2 and #3 -> third
        const int at = Pos(table, nm);
        return at >= 0 ? 2 * at : big + incoming;
    };
    std::vector<std::pair<int, std::string>> keyed;
    keyed.reserve(names.size());
    for (std::size_t i = 0; i < names.size(); ++i) { keyed.emplace_back(rank(names[i], static_cast<int>(i)), names[i]); }
    std::stable_sort(keyed.begin(), keyed.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (std::size_t i = 0; i < names.size(); ++i) { names[i] = keyed[i].second; }
    return best;
}

bool IsEightRackLockPiece(const std::string& name)
{
    return name == "Ensnaring Bridge" || name == "The Rack" || name == "Shrieking Affliction";
}
}  // namespace eightrack

namespace
{
bool PickOrderOn()
{
    static const bool env = EnvOn("MTG_8RACK_PICK_ORDER");   // DEFAULT OFF: USER-owned ORDER (8R-1)
    return env;
}
bool LockPiecesOn()
{
    static const bool env = EnvOn("MTG_8RACK_LOCK_PIECES", true);   // DEFAULT ON (int13k-f integration, coordinator 2027-01-02; was OFF per the ideas brief): a classification
    return env;
}
}  // namespace

void EightRackDuel::OrderHandDiscardPicks(const GameState& s, int target, const CardDefinition& def,
                                          std::vector<std::string>& names) const
{
    // The base order first (highest mana value, then name), so a name no table holds keeps a deterministic place.
    DuelBase<EightRackProvider>::OrderHandDiscardPicks(s, target, def, names);
    if (!PickOrderOn() || target == s.active_player_index) { return; }   // our own hand (a self target): the base order
    (void)eightrack::OrderPicksByTable(s, target, Opp().decklist, names);
}

bool EightRackDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    return LockPiecesOn() && eightrack::IsEightRackLockPiece(def.card.m_name.str());
}
