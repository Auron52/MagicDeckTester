#include "MidrangeBurnDuel.h"
#include "DeckPrunes.h"
#include "AggroPrunes.h"
// MidrangeBurn duel overrides (see MidrangeBurnDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* MidrangeBurnDuel::DuelName() const { return "MidrangeBurnDuel"; }

namespace
{
bool GenericDiscardOn()
{
    static const bool env = EnvOn("MTG_MIDBURN_DUEL_GENERIC_DISCARD");
    return heurarm::Flag(heurarm::MIDBURN_DUEL_GENERIC_DISCARD, env);
}
}  // namespace

std::vector<int> MidrangeBurnDuel::CleanupDiscardCandidates(
    const GameState& s, const std::vector<std::string>* required_pieces) const
{
    if (GenericDiscardOn()) { return DeckProvider::CleanupDiscardCandidates(s, required_pieces); }
    return MidrangeBurnProvider::CleanupDiscardCandidates(s, required_pieces);
}

std::vector<int> MidrangeBurnDuel::CleanupDiscardShedOrder(
    const GameState& s, const std::vector<std::string>* required_pieces) const
{
    if (GenericDiscardOn()) { return DeckProvider::CleanupDiscardCandidates(s, required_pieces); }
    return MidrangeBurnProvider::CleanupDiscardShedOrder(s, required_pieces);
}

bool MidrangeBurnDuel::CleanupDiscardShedStable() const
{
    if (GenericDiscardOn()) { return true; }
    return MidrangeBurnProvider::CleanupDiscardShedStable();
}

// ---- prunes-deck items 10 and 11 (duel/DeckPrunes.h) -------------------------------------------------------------------
bool MidrangeBurnDuel::RestrictsFixedBurnCreatureTargets() const
{
    return deckprune::MBurnMustKillOn() || DuelBase<MidrangeBurnProvider>::RestrictsFixedBurnCreatureTargets();
}

bool MidrangeBurnDuel::FixedBurnCreatureTargetAdmitted(const GameState& s, int caster, const CardDefinition& d,
                                                       const Permanent& target) const
{
    if (!DuelBase<MidrangeBurnProvider>::FixedBurnCreatureTargetAdmitted(s, caster, d, target)) { return false; }
    return !deckprune::MBurnMustKillOn() || deckprune::BurnCreatureTargetAdmitted(s, caster, target);
}

bool MidrangeBurnDuel::LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const
{
    if (!DuelBase<MidrangeBurnProvider>::LandPlayOffered(s, controller, def)) { return false; }
    if (deckprune::MBurnT1MountainOn() && !deckprune::FirstLandOffered(s, controller, def)) { return false; }
    // spd-pruneaggro MOUNTAIN_FIRST (DEFAULT OFF): item 11's order on every later drop. The beyond-horizon greedy drop
    // honours it too with the lever on (GreedyLandHonoursOffer is already true while item 11 is on).
    const bool on = aggroprune::MBurnMountainFirstOn();
    if ((!on && !aggroprune::CensusOn()) || HumanPlayActive() || DecisionUnpruned()) { return true; }
    const bool offered = aggroprune::MountainFirstOffered(s, controller, def, Opp());
    if (!offered) { aggroprune::Census("MBURN_MOUNTAIN_FIRST", "land", 1, 0, on); }
    return offered || !on;
}

bool MidrangeBurnDuel::GreedyLandHonoursOffer() const
{
    return deckprune::MBurnT1MountainOn() || aggroprune::MBurnMountainFirstOn()
        || DuelBase<MidrangeBurnProvider>::GreedyLandHonoursOffer();
}

// ---- spd-pruneaggro (duel/AggroPrunes.h) -------------------------------------------------------------------------------
// FixedBurnCandidates calls this outside human play / the unpruned gate only.
void MidrangeBurnDuel::MultiBurnCreatureShortlist(const GameState& s, int caster, const CardDefinition& d,
                                                  std::vector<int>& creature_numbers) const
{
    DuelBase<MidrangeBurnProvider>::MultiBurnCreatureShortlist(s, caster, d, creature_numbers);
    const bool on = aggroprune::MBurnBlazeShortlistOn();
    if (!on && !aggroprune::CensusOn()) { return; }
    std::vector<int> v = creature_numbers;
    const int before = static_cast<int>(v.size());
    if (!aggroprune::BlazeShortlist(s, caster, Opp(), v)) { return; }
    aggroprune::Census("MBURN_BLAZE_SHORTLIST", d.card.m_name.c_str(), before, static_cast<int>(v.size()), on);
    if (on) { creature_numbers.swap(v); }
}

bool MidrangeBurnDuel::RestrictsCollectedActions() const
{
    return aggroprune::MBurnFireblastHoldOn() || aggroprune::CensusOn()
        || DuelBase<MidrangeBurnProvider>::RestrictsCollectedActions();
}

// TurnSolver's CollectActions tail (both mains; the search, the rollout, the d0 runner and the executor alike; never
// human play). A held Fireblast simply is not among the plan's castable cards: every other plan, the idle pass included,
// is unchanged.
bool MidrangeBurnDuel::CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const
{
    if (!DuelBase<MidrangeBurnProvider>::CollectedActionAllowed(s, a, is_pre_combat)) { return false; }
    if (a.kind != Action::Kind::CastFromHand || DecisionUnpruned()) { return true; }
    const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().LookupInterned(a.card_name);
    if (d == nullptr || !d->params.sacrifice_mountains_alternative) { return true; }
    const bool on = aggroprune::MBurnFireblastHoldOn();
    if (!on && !aggroprune::CensusOn()) { return true; }
    const char* why = nullptr;
    const bool offered = aggroprune::FireblastOffered(s, s.active_player_index, Opp(), false, &why);
    if (!offered) { aggroprune::Census("MBURN_FIREBLAST_HOLD", is_pre_combat ? "main1" : "main2", 1, 0, on); }
    return offered || !on;
}

void MidrangeBurnDuel::DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const
{
    DuelBase<MidrangeBurnProvider>::DuelResponseMenu(c, out);
    // FIREBLAST_HOLD in the opponent's END STEP (combat windows keep it: killing an attacker is not the held face use).
    // The responder's own state (c.owner) has the responder as player 0.
    if ((aggroprune::MBurnFireblastHoldOn() || aggroprune::CensusOn()) && !c.human && c.owner != nullptr
        && c.window == duelhook::Window::EndStep && !aggroprune::FireblastOffered(*c.owner, 0, Opp(), true))
    {
        const std::size_t before = out.size();
        const bool on_fb = aggroprune::MBurnFireblastHoldOn();
        std::vector<duelresp::Option> kept;
        std::size_t n_fb = 0;
        for (const duelresp::Option& o : out)
        { if (o.label.rfind("Fireblast", 0) == 0) { ++n_fb; } }
        if (n_fb > 0)
        {
            aggroprune::Census("MBURN_FIREBLAST_HOLD", "end-step", static_cast<int>(before),
                               static_cast<int>(before - n_fb), on_fb);
            if (on_fb)
            {
                kept.reserve(before - n_fb);
                for (duelresp::Option& o : out) { if (o.label.rfind("Fireblast", 0) != 0) { kept.push_back(std::move(o)); } }
                out.swap(kept);
            }
        }
    }
    const bool on = aggroprune::MBurnWindowMustKillOn();
    if ((!on && !aggroprune::CensusOn()) || c.human || c.window != duelhook::Window::EndStep || c.active == nullptr)
    { return; }
    std::vector<char> admit(out.size(), 1);
    std::size_t n_keep = 0;
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        admit[i] = aggroprune::BurnWindowOptionAdmitted(out[i].label, *c.active) ? 1 : 0;
        n_keep += admit[i] ? 1u : 0u;
    }
    if (n_keep == out.size()) { return; }
    aggroprune::Census("MBURN_WINDOW_MUSTKILL", "end-step", static_cast<int>(out.size()), static_cast<int>(n_keep), on);
    if (!on) { return; }
    std::vector<duelresp::Option> kept;
    kept.reserve(n_keep);
    for (std::size_t i = 0; i < out.size(); ++i) { if (admit[i]) { kept.push_back(std::move(out[i])); } }
    out.swap(kept);
}
