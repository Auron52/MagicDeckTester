#include "StompyDuel.h"
#include "../HeuristicArm.h"   // heurarm::t_job_name (the ST3 trace names its batch job)
#include "../../core/EnvFlags.h"
#include "DeckPrunes.h"
#include "AggroPrunes.h"
#include <cstdio>
// Stompy Surprise duel overrides (see StompyDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* StompyDuel::DuelName() const { return "StompyDuel"; }

std::string StompyDuel::DuelMulliganKey() const
{
    return DuelBase<StompyProvider>::DuelMulliganKey() + "|" + Opp().Key();
}

// prunes-deck item 8: the shortlist over the contender list (DeckPrunes.h states the conditions and the floor).
std::vector<std::string> StompyDuel::TutorCandidates(const GameState& s, int controller, const CardParams& pp) const
{
    std::vector<std::string> base = DuelBase<StompyProvider>::TutorCandidates(s, controller, pp);
    if (!deckprune::StompyTutorShortlistOn() || HumanPlayActive() || DecisionUnpruned(UnprunedGate::Tutor)
        || !(pp.tutor_to_top || pp.tutor_to_battlefield_single) || base.size() <= 1)
    { return base; }
    const std::vector<std::string> all = GenericProvider::TutorCandidates(s, controller, pp);
    return deckprune::StompyTutorShortlist(s, controller, Opp(), base, all, pp.tutor_to_battlefield_single);
}

// R2-63 / USER ruling 7: Vaultborn joins the Natural Order / Worldly Tutor contenders against a removal-heavy opponent,
// "especially the type that exiles" -- the profile's exile_removal bit (EE: Oblivion Ring, Parallax Wave). Else
// unchanged ("Otherwise you probably want the immediate threat").
bool StompyDuel::TutorOffersRefillBody() const { return Opp().exile_removal; }

// R2-34 / USER ruling 6: Ghalta can hold creatures through a known sweeper.
// Goldfish and opponents without that profile bit retain the put-all line.
bool StompyDuel::OffersPutSubset(const GameState&, int, const CardDefinition& def) const
{ return def.params.etb_put_creature_cards_from_hand && Opp().has_sweepers; }

// ST3 (USER-approved 2026-12-20: "with 1v1 we do need different heuristics for things like the stompy 'lethal' case.
// That isn't to say we don't go for it in a good number of cases, though."; and: "we need to consider all removal,
// counterspells etc., not even just Parallax Wave"). The USER-authored tutor ranking collapses Worldly Tutor / Natural
// Order to the earliest-lethal pick alone when its swing read is certain, and that read assumes nothing stands in the
// way (the goldfish premise DuelBase already rejected for the board-lethal short-circuit). In a duel the read is NOT
// certain, and the tutor offers its ordinary contender list instead (the lethal pick still first, so the search goes
// for it whenever it holds up), when the opponent:
//   * controls a creature that can block the swing (animated permanents included: Opalescence bodies). This turn's
//     swing (kill_in_turns == 0) meets the UNTAPPED ones; a later swing meets every one (they untap first);
//   * controls a Parallax Wave holding a fade counter (it exiles an attacker per counter);
//   * plays interaction (OpponentProfile::has_interaction: counterspells, removal of any kind, sweepers, flash
//     creatures) and can still use it before the swing: a later swing always (the opponent gets a turn and a draw),
//     this turn's only while the opponent holds a card.
// OWED: an attack restriction (Ensnaring Bridge, USER 2026-12-20: "With that out you likely cannot attack at all with
// Craterhoof or pumped creatures"; Moat, Propaganda ...) must contest the read too. No card in cards.json restricts
// attacks today; whoever implements one adds it here and to the swing formula.
// MTG_DUEL_STOMPY_ST3_TRACE=1: one stderr line per contested certain read (diagnostic only).
bool StompyDuel::TutorKillContested(const GameState& s, int controller, int kill_in_turns) const
{
    int blockers = 0, waves = 0;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == controller) { continue; }
        if ((q.card.IsCreature() || q.is_animated) && (!q.tapped || kill_in_turns > 0)) { ++blockers; }
        if (q.fade_counters > 0)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
            if (d != nullptr && d->params.fade_exile_target_creature) { ++waves; }
        }
    }
    const Player& opp = s.players[static_cast<std::size_t>(1 - controller)];
    const bool answer = Opp().has_interaction && (kill_in_turns > 0 || !opp.hand.empty());
    const bool contested = blockers > 0 || waves > 0 || answer;
    static const bool s_trace = EnvOn("MTG_DUEL_STOMPY_ST3_TRACE");
    if (s_trace && contested)
    {
        std::fprintf(stderr, "[st3] job=%s T%d kill+%d blockers=%d waves=%d answer=%d oppL=%d\n",
                     heurarm::t_job_name != nullptr ? heurarm::t_job_name : "-", s.turn_number, kill_in_turns,
                     blockers, waves, answer ? 1 : 0, opp.life);
    }
    return contested;
}

// ==== ST1: STOMPY'S THREAT TIERS (s12fix-tiefix item 17) =============================================================
// WHY. S11__EE__Stompy__00 seq 21-23: EE's Oblivion Ring chose between Llanowar Elves and Fyndhorn Elves (an exact tie
// of two identical cards) and Priest of Titania. Stompy declared no tiers, so EE's removal order was the generic
// RemovalValue (nonland, mana value, untapped): Priest (MV 2) already led the elves, and Archdruid (MV 3) Priest, but a
// resolved Craterhoof (MV 8) ranked no differently from any fatty, a Sol Ring (MV 1) ranked with the dorks, and Elderscale
// Wurm's life floor never lifted it when the remover races. (The seq-23 choice itself was NOT a tie: see
// logs/duel/s12fix-tiefix.md; the O-Ring on Priest scored worse than on an elf in two of the eight worlds.)
// Read from the REMOVER's state (our permanents are projections there: "<name> (opp)"). Public information only: the
// battlefield, life totals, the turn. Tiers (DecisionProvider::ThreatTier: tier * kThreatTierStep + a sub-score):
//   T0  Elderscale Wurm while the remover races: Stompy's life <= 7 + the remover's on-board power (its floor at 7 stops
//       the remover's combat clock cold; EE's only win is combat damage).
//   T1  the fatties on board (Ghalta, Worldspine Wurm, Apex Altisaur, Terastodon, Vaultborn Tyrant, Elderscale Wurm
//       otherwise), by power. Elvish Archdruid and Priest of Titania while no fatty (nor a Craterhoof) is out and Stompy
//       has 4 or fewer mana sources or it is turn 1-3 (they are the mana for Natural Order and the hard casts; Archdruid above Priest: it is also the
//       Elf lord). Call of the Wild with 4+ mana sources. The one-drop mana (Llanowar / Fyndhorn / Elvish Mystic, Sol
//       Ring) on turns 1-3 with no fatty out, BELOW Priest and Archdruid.
//   T2  Craterhoof Behemoth's resolved body (a 5/5 haste trampler: its value was the trigger, but it still outranks a
//       dork -- an amendment to the draft's T3, per the fix queue's "Priest, Archdruid, Craterhoof above the one-drop
//       mana elves"), Hornet Queen, Archdruid / Priest / Call of the Wild outside their T1 condition, World War Hulk,
//       the one-drop mana later, any other creature (tokens) by power.
//   T3  lands.
// Only default-OFF levers read a tier as more than an order (deckprune::OwnerDeclaresKeyThreat: Terastodon's "clearly
// hit" under MTG_DUEL_PERM_RANK, the tutor shortlist's Breaker condition under MTG_DUEL_STOMPY_TUTOR_SHORTLIST).
namespace
{
bool StompyThreatOn()
{
    static const bool s_env = EnvOn("MTG_DUEL_STOMPY_THREAT", true);   // DEFAULT ON (an order); =0 = no declaration
    return s_env;
}
bool IsStompyFatty(const std::string& n)
{
    return n == "Ghalta, Stampede Tyrant" || n == "Worldspine Wurm" || n == "Apex Altisaur" || n == "Terastodon"
        || n == "Vaultborn Tyrant" || n == "Elderscale Wurm";
}
bool IsOneDropMana(const std::string& n)
{ return n == "Llanowar Elves" || n == "Fyndhorn Elves" || n == "Elvish Mystic" || n == "Sol Ring"; }
}  // namespace

int StompyDuel::ThreatTier(const GameState& s, int perm_index, const ThreatCtx& /*ctx*/) const
{
    if (!StompyThreatOn() || perm_index < 0 || perm_index >= static_cast<int>(s.battlefield.size())) { return 0; }
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    const int owner = p.controller_index, remover = 1 - owner;
    const std::string n = duelprov::BaseName(p);
    constexpr int T = kThreatTierStep;
    bool fatty_out = false;
    int sources = 0, remover_power = 0;
    for (const Permanent& q : s.battlefield)
    {
        const bool body = q.card.IsCreature() || q.is_animated;
        if (q.controller_index == remover)
        {
            if (body) { remover_power += std::max(0, q.EffectivePower()); }
            continue;
        }
        if (q.controller_index != owner) { continue; }
        const std::string qn = duelprov::BaseName(q);
        if (body && (IsStompyFatty(qn) || qn == "Craterhoof Behemoth")) { fatty_out = true; }   // a body that outranks the mana
        if (q.card.IsLand() || IsOneDropMana(qn) || qn == "Priest of Titania" || qn == "Elvish Archdruid") { ++sources; }
    }
    const int power = std::max(0, p.EffectivePower());
    const bool early = !fatty_out && s.turn_number <= 3;
    if (n == "Elderscale Wurm" && owner >= 0 && owner < static_cast<int>(s.players.size())
        && s.players[static_cast<std::size_t>(owner)].life <= 7 + remover_power)
    { return 4 * T + 20; }
    if (IsStompyFatty(n)) { return 3 * T + 40 + std::min(power, 50); }
    const bool mana_key = !fatty_out && (sources <= 4 || early);   // early: never below the one-drop mana
    if (n == "Elvish Archdruid") { return mana_key ? 3 * T + 20 : 2 * T + 60; }
    if (n == "Priest of Titania") { return mana_key ? 3 * T + 15 : 2 * T + 55; }
    if (n == "Call of the Wild") { return sources >= 4 ? 3 * T + 10 : 2 * T + 30; }
    if (IsOneDropMana(n)) { return early ? 3 * T + 5 : 2 * T + 20; }
    if (n == "Craterhoof Behemoth") { return 2 * T + 90; }
    if (n == "Hornet Queen") { return 2 * T + 70; }
    if (n == "World War Hulk") { return 2 * T + 40; }
    if (p.card.IsLand()) { return 1 * T; }
    if (p.card.IsCreature() || p.is_animated) { return 2 * T + std::min(power, 19); }
    return 0;
}

// ==== spd-pruneaggro (duel/AggroPrunes.h) ===============================================================================
// The land menu: Turntimber's land face last (MDFC_LAND_LAST). HumanPlayActive / DecisionUnpruned are checked by the
// land-menu call site (TurnSolver) already; checked again so a census never counts a human menu.
bool StompyDuel::LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const
{
    if (!DuelBase<StompyProvider>::LandPlayOffered(s, controller, def)) { return false; }
    const bool on = aggroprune::MdfcLandLastOn();
    if ((!on && !aggroprune::CensusOn()) || HumanPlayActive() || DecisionUnpruned()) { return true; }
    const bool offered = aggroprune::MdfcLandFaceOffered(s, controller, def, Opp());
    if (!offered) { aggroprune::Census("MDFC_LAND_LAST", "Stompy", 1, 0, on); }
    return offered || !on;
}

// Natural Order's victims: the sound fold always with its lever (DEFAULT ON), the class prune with its own (DEFAULT OFF).
void StompyDuel::SacCostVictimShortlist(const GameState& s, const CardDefinition& spell, std::vector<int>& victims) const
{
    DuelBase<StompyProvider>::SacCostVictimShortlist(s, spell, victims);
    const bool fold = aggroprune::StompyNoVictimFoldOn();
    const bool prune = aggroprune::StompyNoVictimOn();
    const bool census = aggroprune::CensusOn();
    if (!fold && !prune && !census) { return; }
    const int before = static_cast<int>(victims.size());
    std::vector<int> v = victims;
    if (aggroprune::NoVictimShortlist(s, v, fold || census, prune || census))
    {
        // The census reports the combined would-be shrink; what is applied is what the levers allow.
        std::vector<int> applied = victims;
        const bool changed = aggroprune::NoVictimShortlist(s, applied, fold, prune);
        aggroprune::Census("STOMPY_NO_VICTIM", "natural-order", before, static_cast<int>(v.size()), changed);
        if (changed) { victims.swap(applied); }
    }
}
