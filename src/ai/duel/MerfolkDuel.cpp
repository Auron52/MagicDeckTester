#include "MerfolkDuel.h"
#include "../../core/SpellEffects.h"
#include "DeckPrunes.h"
#include "AggroPrunes.h"
#include "../DuelDefenderModel.h"   // s12fix-deck3 item 1: dueldef::ProjectionBaseDef (the Wave projection's card)

#include <cstdio>
#include <map>
#include <string>
// Merfolk duel overrides (see MerfolkDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* MerfolkDuel::DuelName() const { return "MerfolkDuel"; }

// R2-59. The goldfish prune ("the goldfish opponent does not use mana; one Island is enough for every Tide Shaper
// bonus") keeps one opposing land and none once an opposing Island exists. A real opponent taps its lands for coloured
// mana (and hosts Auras on them), and a second Island turns off a second source, so every land is a target again --
// the generic set (DecisionProvider::KickedIslandizeTargets), still the zero "no land" entry when none exists.
// SOUND IDENTITY FOLD: two lands with the same controller and name that are field-identical apart from their card
// number (LegendCopiesInterchangeable: tapped state, counters, no attachment either way, no riders) reach the same
// state up to that number when islandized; one per class is kept (the first in battlefield order).
std::vector<int> MerfolkDuel::KickedIslandizeTargets(const GameState& s, int controller) const
{
    std::vector<int> all = DecisionProvider::KickedIslandizeTargets(s, controller);
    if (all.size() <= 1) { return all; }
    std::vector<int> kept_idx;   // battlefield indices of the kept representatives
    std::vector<int> out;
    for (int num : all)
    {
        int idx = -1;
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { idx = i; break; } }
        if (idx < 0) { out.push_back(num); continue; }
        const Permanent& p = s.battlefield[static_cast<std::size_t>(idx)];
        bool dup = false;
        for (int k : kept_idx)
        {
            const Permanent& q = s.battlefield[static_cast<std::size_t>(k)];
            if (q.controller_index != p.controller_index || q.card.m_name != p.card.m_name) { continue; }
            if (LegendCopiesInterchangeable(s, std::vector<int>{ k, idx })) { dup = true; break; }
        }
        if (dup) { continue; }
        kept_idx.push_back(idx);
        out.push_back(num);
    }
    IslandizeHostOrder(s, controller, out);   // MER4 (lever off: no reorder)
    return out;
}

// ==== E1 / MER1-MER4: THREAT TIERS (docs/design/duel-threat-tiers-draft.md section 3) ===================================
namespace
{
// The four +1/+1 Merfolk lords (cards.json: subtypes_affected Merfolk, power_bonus 1); the first two grant islandwalk.
bool IsIslandwalkLordName(const std::string& n) { return n == "Lord of Atlantis" || n == "Master of the Pearl Trident"; }
bool IsLordName(const std::string& n)
{
    return IsIslandwalkLordName(n) || n == "Merfolk Mistbinder" || n == "Vodalian Hexcatcher";
}
// This permanent makes an opposing land an Island: a Spreading Seas on it, or a kicked Tide Shaper's link
// (Permanent::islandize_target names the land; the projection carries it across, DuelChannel Snapshot WP8).
bool IsIslandMaker(const GameState& s, const Permanent& p)
{
    if (p.islandize_target == 0 || p.islandize_target == p.card.m_number) { return false; }
    for (const Permanent& q : s.battlefield)
    {
        if (q.card.m_number == p.islandize_target) { return q.controller_index != p.controller_index && q.card.IsLand(); }
    }
    return false;
}
bool OwnerHasLord(const GameState& s, int owner, bool islandwalk_only)
{
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != owner) { continue; }
        const std::string n = duelprov::BaseName(q);
        if (islandwalk_only ? IsIslandwalkLordName(n) : IsLordName(n)) { return true; }
    }
    return false;
}
bool PlayerControlsIsland(const GameState& s, int player)
{
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == player && q.card.IsLand() && LandHasSubtypeNow(s, q, "Island")) { return true; }
    }
    return false;
}
}  // namespace

// Read from the REMOVER's state (our permanents are projections there: "<name> (opp)"; an Image copy keeps its printed
// name in copy_printed_name; Aether Vial's charge counters do NOT travel, so the Vial reads T2 there). Tiers:
//   T0  (MER2, lever) an islandwalk lord while the remover controls an Island; the Island-maker while an islandwalk lord
//       of ours is out.
//   T1  Lord of Atlantis, Master of the Pearl Trident (+10: islandwalk), Merfolk Mistbinder (+5), Vodalian Hexcatcher
//       (+15 with a spare Merfolk to sacrifice, else +5); an Image copying a lord sits 1 below the real one (a
//       permanent answer prefers the real lord; the draft's "prefer the Image for a TEMPORARY Wave exile" tie-break is
//       NOT applied here: the tier cannot see which answer reads it). Aether Vial at 2+ charge counters.
//   T2  Aether Vial; the Island-maker otherwise (+20: a Force of Vigor target that switches islandwalk off); the bodies
//       (Silvergill Adept, Kumena's Speaker, Tide Shaper, Cosi's Trickster, any other Merfolk creature), + mana value.
//   T3  lands.
int MerfolkDuel::ThreatTier(const GameState& s, int perm_index, const ThreatCtx& /*ctx*/) const
{
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    const int owner = p.controller_index, remover = 1 - owner;
    const std::string n = duelprov::BaseName(p);
    constexpr int T = kThreatTierStep;
    const bool mer2 = duelprov::Mer2On();
    if (IsLordName(n))
    {
        const bool image = p.copy_printed_name.str() == "Phantasmal Image";
        int sub = 5;
        if (IsIslandwalkLordName(n)) { sub = 10; }
        if (n == "Vodalian Hexcatcher")
        {
            int merfolk = 0;
            for (const Permanent& q : s.battlefield)
            {
                if (q.controller_index == owner && q.card.m_number != p.card.m_number && q.card.IsCreature()
                    && CardHasSubtype(q.card, "Merfolk")) { ++merfolk; }
            }
            sub = merfolk > 0 ? 15 : 5;
        }
        if (image) { sub -= 1; }
        if (mer2 && IsIslandwalkLordName(n) && PlayerControlsIsland(s, remover))
        {
            duelprov::ThreatCensus("MER2", "lord");
            return 4 * T + sub;
        }
        return 3 * T + sub;
    }
    if (IsIslandMaker(s, p))
    {
        if (mer2 && OwnerHasLord(s, owner, /*islandwalk_only=*/true))
        {
            duelprov::ThreatCensus("MER2", "island-maker");
            return 4 * T + 20;
        }
        return 2 * T + 20;
    }
    if (n == "Aether Vial") { return (p.charge_counters >= 2 ? 3 * T : 2 * T); }
    if (p.card.IsLand()) { return 1 * T; }
    if (p.card.IsCreature() || p.is_animated)
    { return 2 * T + std::min(T - 30, std::max(0, p.card.m_mana_cost.ManaValue())); }
    return 0;
}

bool MerfolkDuel::ThreatAnswerFirst(const GameState& s, int perm_index) const
{
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    if (IsLordName(duelprov::BaseName(p))) { return true; }
    return IsIslandMaker(s, p) && OwnerHasLord(s, p.controller_index, /*islandwalk_only=*/false);
}

// MER4 (USER Q-C 2026-12-19: "A land with Utopia Sprawl is often a good target for merfolk because it provides extra
// value beyond making colours more difficult."). An islandized land is no Forest, so Utopia Sprawl's "Enchant Forest"
// falls off (DuelChannel MsgKind::Island, SweepOrphanedAuras; CR 303.4d / 704.5m). ORDER only: an OPPOSING land
// enchanted by Utopia Sprawl first, then an opposing nonbasic land that makes {W} (Enchanted Evening's Temple Garden /
// Sunpetal Grove), then the rest in the engine's order. Every target stays offered.
int MerfolkDuel::Mer4Rank(const GameState& s, int controller, int num) const
{
    int li = -1;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { li = i; break; } }
    if (li < 0) { return 0; }
    const Permanent& land = s.battlefield[static_cast<std::size_t>(li)];
    if (land.controller_index == controller || !land.card.IsLand()) { return 0; }
    for (const Permanent& a : s.battlefield)
    {
        if (a.aura_attached_to == num && duelprov::BaseName(a) == "Utopia Sprawl") { return 2; }
    }
    if (!land.card.HasSupertype(Supertype::Basic))
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(duelprov::BaseName(land));
        if (d != nullptr && std::find(d->params.produces.begin(), d->params.produces.end(), Color::White)
                                != d->params.produces.end()) { return 1; }
    }
    return 0;
}

// spd-pruneaggro: the order below, then MTG_DUEL_MERFOLK_ISLAND_SHORTLIST (AggroPrunes.h IslandShortlist) on its result.
static void MerfolkIslandShortlistAfterOrder(const GameState& s, int controller, std::vector<int>& land_numbers)
{
    const bool on = aggroprune::MerfolkIslandShortlistOn();
    if ((!on && !aggroprune::CensusOn()) || HumanPlayActive() || DecisionUnpruned()) { return; }
    std::vector<int> v = land_numbers;
    const int before = static_cast<int>(v.size());
    if (!aggroprune::IslandShortlist(s, controller, v)) { return; }
    aggroprune::Census("MERFOLK_ISLAND_SHORTLIST", "islandize", before, static_cast<int>(v.size()), on);
    if (on) { land_numbers.swap(v); }
}

void MerfolkDuel::IslandizeHostOrder(const GameState& s, int controller, std::vector<int>& land_numbers) const
{
    IslandizeHostOrderImpl(s, controller, land_numbers);
    MerfolkIslandShortlistAfterOrder(s, controller, land_numbers);
}

void MerfolkDuel::IslandizeHostOrderImpl(const GameState& s, int controller, std::vector<int>& land_numbers) const
{
    if (land_numbers.size() < 2) { return; }
    const bool mer4 = duelprov::Mer4On();
    if (duelprov::LandHateNeedOn())
    {
        // USER Q5: the land whose loss most damages the victim's colours first; MER4's rule breaks ties (the fallback).
        LandHateNeedOrder(s, controller, land_numbers,
                          [&](int num) { return mer4 ? Mer4Rank(s, controller, num) : 0; });
        IslandizeNoOpLast(s, controller, land_numbers);   // s9fix-rules item 6 (DuelBase.h)
        return;
    }
    if (mer4)
    {
        const std::vector<int> before = land_numbers;
        std::stable_sort(land_numbers.begin(), land_numbers.end(),
                         [&](int a, int b) { return Mer4Rank(s, controller, a) > Mer4Rank(s, controller, b); });
        if (land_numbers != before) { duelprov::ThreatCensus("MER4", "islandize"); }
    }
    IslandizeNoOpLast(s, controller, land_numbers);   // s9fix-rules item 6 (DuelBase.h): after MER4, a stable partition
}

static void MerfolkHexVictimFilter(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out);

// ==== prunes-deck item 7: AETHER VIAL WINDOWS BY PURPOSE (duel/DeckPrunes.h; MTG_DUEL_VIAL_WINDOWS, DEFAULT OFF) ========
// ==== s12fix-deck3 item 1 (set 11 FIX-QUEUE #39): SINK INTO STUPOR ON A CHARGED PARALLAX WAVE WAITS FOR THE END STEP ====
// MTG_DUEL_SINK_WAVE_EOT, DEFAULT OFF (a LOSSY provider restriction: the USER's call after its census + A/B; logs/duel/
// s12fix-deck3.md). AB__CH__EE__Merfolk__00 r4 seq 42 / r5 seq 53: Merfolk bounced Enchanted Evening's Parallax Wave in
// its own main 1; EE answered by exiling four Merfolk with the Wave's counters, they came back summoning sick, and the
// attack was lost twice (the game with it). The same Sink cast in EE's END STEP (OpponentResponses section 6 offers
// Sink's permanent mode there) brings the exiled team back before our turn, untapped and able to attack, and EE cannot
// recast the Wave (a sorcery-speed enchantment) before that attack; cast in our own main, the Wave is back (five fresh
// counters) before our next one.
// THE RULE (search enumerations only, g_search_candidate_enum, like the Vial windows rule: the beyond-horizon playout
// models no instant window, so its main-phase cast is its stand-in): an own-turn cast of a single-target bounce (Sink into
// Stupor; IsSingleTargetBounceSpell) whose target is the OTHER side's fade-exile source (Parallax Wave's projection,
// card data: fade_exile_target_creature) still holding a counter is not offered when the bounce buys nothing this turn:
//   * in MAIN 2 always (our attack is over; the end step returns the same Wave one turn later for EE), and
//   * in MAIN 1 when the Wave's counters cover every creature of ours that could attack this turn (CanAttackFull): the
//     defender's answer (dueldef::ApplyDefenderWaveRemovalResponse, the search model) would exile them all in response,
//     so no attack is gained. With fewer counters than attackers the main-1 bounce clears the way for the surplus and
//     stays offered (the search prices it).
// Every other target, the spell mode, and "do nothing more" stay offered; human play keeps everything.
// WHY IT IS LOSSY (hence OFF): waiting gives the Wave's controller a turn -- a Sterling Grove cast then shrouds the Wave (no
// end-step target at all), an Opalescence makes the Wave + Opalescence loop live (the end-step bounce is answered by the
// for-good loop), and a Wave held in hand over its upkeep loses a fade counter only if it stays. The bounce's spell mode
// against that Opalescence / Grove cast remains offered in their after-cast window.
// CENSUS (MTG_DUEL_SINK_WAVE_EOT_CENSUS=1, print only, either lever state): one stderr line per (job, site, verdict) at the
// first firing and every power of two after it -- `drop` (the lever removed the cast), `would` (lever off: it would have).
namespace
{
bool SinkWaveEotOn()
{
    static const bool env = EnvOn("MTG_DUEL_SINK_WAVE_EOT");   // DEFAULT OFF (lossy; USER-owned); =1 on
    return env;
}
bool SinkWaveEotCensusOn()
{
    static const bool env = EnvOn("MTG_DUEL_SINK_WAVE_EOT_CENSUS");   // print only
    return env;
}
void SinkWaveEotCensus(const char* site, bool dropped)
{
    if (!SinkWaveEotCensusOn()) { return; }
    thread_local std::map<std::string, long long> t_n;
    const char* job = heurarm::t_job_name != nullptr ? heurarm::t_job_name : "-";
    const std::string key = std::string(job) + "|" + site + "|" + (dropped ? "drop" : "would");
    const long long n = ++t_n[key];
    if ((n & (n - 1)) != 0) { return; }
    std::fprintf(stderr, "[sinkwave-census] job=%s site=%s verdict=%s n=%lld\n", job, site, dropped ? "drop" : "would", n);
}
}   // namespace

// True when `a` is an own-turn bounce of the other side's charged fade-exile source that buys nothing this turn (above).
bool SinkWaveWaitsForEndStep(const GameState& s, const Action& a, bool is_pre_combat)
{
    if (a.kind != Action::Kind::CastFromHand || a.enchant_target <= 0 || !s.duel_hex_search) { return false; }
    const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().Lookup(a.card_name.str());
    if (d == nullptr || !IsSingleTargetBounceSpell(d->params)) { return false; }
    const int me = s.active_player_index;
    const Permanent* wave = nullptr;
    for (const Permanent& p : s.battlefield)
    {
        if (p.card.m_number == a.enchant_target) { wave = &p; break; }
    }
    if (wave == nullptr || wave->controller_index == me || wave->fade_counters < 1) { return false; }
    const CardDefinition* wd = dueldef::ProjectionBaseDef(*wave);
    if (wd == nullptr || !wd->params.fade_exile_target_creature) { return false; }
    if (!is_pre_combat) { return true; }
    int attackers = 0;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == me && CanAttackFull(q, s.battlefield, me)) { ++attackers; }
    }
    return wave->fade_counters >= attackers;
}

bool MerfolkDuel::RestrictsCollectedActions() const
{
    return deckprune::VialWindowsOn() || SinkWaveEotOn() || SinkWaveEotCensusOn()
        || DuelBase<MerfolkProvider>::RestrictsCollectedActions();
}

bool MerfolkDuel::CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const
{
    if (!DuelBase<MerfolkProvider>::CollectedActionAllowed(s, a, is_pre_combat)) { return false; }
    if ((SinkWaveEotOn() || SinkWaveEotCensusOn()) && g_search_candidate_enum
        && SinkWaveWaitsForEndStep(s, a, is_pre_combat))
    {
        SinkWaveEotCensus(is_pre_combat ? "main1" : "main2", SinkWaveEotOn());
        if (SinkWaveEotOn()) { return false; }
    }
    // The searched enumerations only: the playout (g_search_candidate_enum false) models no instant window, so a put held
    // for the opponent's end step would never land there; its main-phase put is the nearest stand-in.
    if (!deckprune::VialWindowsOn() || a.kind != Action::Kind::ActivateVial || !g_search_candidate_enum) { return true; }
    const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().Lookup(a.card_name.str());
    if (d == nullptr) { return true; }
    return deckprune::VialMainPutAllowed(s, s.active_player_index, *d, is_pre_combat);
}

void MerfolkDuel::DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const
{
    DuelBase<MerfolkProvider>::DuelResponseMenu(c, out);
    MerfolkHexVictimFilter(c, out);   // spd-pruneaggro (AggroPrunes.h; MTG_DUEL_MERFOLK_HEX_VICTIM, DEFAULT OFF)
    if (!deckprune::VialWindowsOn() || c.human || c.window != duelhook::Window::EndStep) { return; }
    out.erase(std::remove_if(out.begin(), out.end(), [](const duelresp::Option& o)
    {
        std::string put, face;
        bool decline = false;
        if (!deckprune::ParseVialPutLabel(o.label, put, face, decline)) { return false; }
        const CardDefinition* pd = CardDatabase::Instance().Lookup(put);
        if (pd == nullptr) { return false; }
        const CardDefinition* fd = face.empty() ? nullptr : CardDatabase::Instance().Lookup(face);
        if (!face.empty() && fd == nullptr) { return false; }   // an unknown face: keep (never prune on doubt)
        return !deckprune::VialEndStepPutAllowed(*pd, fd, decline);
    }), out.end());
}

// ==== spd-pruneaggro (duel/AggroPrunes.h) ===============================================================================
bool MerfolkDuel::LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const
{
    if (!DuelBase<MerfolkProvider>::LandPlayOffered(s, controller, def)) { return false; }
    const bool on = aggroprune::MdfcLandLastOn();
    if ((!on && !aggroprune::CensusOn()) || HumanPlayActive() || DecisionUnpruned()) { return true; }
    const bool offered = aggroprune::MdfcLandFaceOffered(s, controller, def, Opp());
    if (!offered) { aggroprune::Census("MDFC_LAND_LAST", "Merfolk", 1, 0, on); }
    return offered || !on;
}

// The engine calls this in human play too (TurnSolver: "the search and human viewer retain every target"): checked here.
void MerfolkDuel::CopyCreatureCandidates(const GameState& s, const CardDefinition& def, std::vector<int>& targets) const
{
    DuelBase<MerfolkProvider>::CopyCreatureCandidates(s, def, targets);
    const bool on = aggroprune::MerfolkImageShortlistOn();
    if ((!on && !aggroprune::CensusOn()) || HumanPlayActive() || DecisionUnpruned()) { return; }
    std::vector<int> v = targets;
    const int before = static_cast<int>(v.size());
    if (!aggroprune::ImageCopyShortlist(s, s.active_player_index, v)) { return; }
    aggroprune::Census("MERFOLK_IMAGE_SHORTLIST", "copy", before, static_cast<int>(v.size()), on);
    if (on) { targets.swap(v); }
}

// Hexcatcher's victims in the response menu (called from DuelResponseMenu after the Vial-window filter).
static void MerfolkHexVictimFilter(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out)
{
    const bool on = aggroprune::MerfolkHexVictimOn();
    if ((!on && !aggroprune::CensusOn()) || c.human) { return; }
    if (c.window == duelhook::Window::AfterAttackers || c.window == duelhook::Window::AfterBlockers) { return; }
    std::vector<std::string> labels;
    labels.reserve(out.size());
    for (const duelresp::Option& o : out) { labels.push_back(o.label); }
    const std::vector<std::size_t> drops = aggroprune::HexVictimDrops(labels);
    if (drops.empty()) { return; }
    aggroprune::Census("MERFOLK_HEX_VICTIM", duelhook::WindowName(c.window), static_cast<int>(out.size()),
                       static_cast<int>(out.size() - drops.size()), on);
    if (!on) { return; }
    std::vector<duelresp::Option> kept;
    kept.reserve(out.size() - drops.size());
    for (std::size_t i = 0; i < out.size(); ++i)
    { if (!std::binary_search(drops.begin(), drops.end(), i)) { kept.push_back(std::move(out[i])); } }
    out.swap(kept);
}
