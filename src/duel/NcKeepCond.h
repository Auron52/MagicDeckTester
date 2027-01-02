#pragma once
// MULLIGAN-KEEP CONDITIONING of a model of the other side's hidden hand (duel NC, docs/design/duel-nc.md 7.9).
//
// The USER (2026-12-26): "we should be taking mulligans into account. i.e. Your opponent wouldn't keep a terrible hand
// and hence you shouldn't expect to see one if they don't mulligan way down in cards. That actually limits what hand they
// could have started with, though the library and cards drawn are generally variance."
//
// A model of player p's hidden hand (DeterminiseSample) used to be a uniform draw of the hidden pool. Here it is a draw
// from the POSTERIOR given what the modelling side has seen, all public:
//   * p kept an opening 7 after `mulls` mulligans (on the play or the draw), bottoming `mulls` of it (London);
//   * since then p made d private hand entries (draws, digs) and the cards M left that hand into public zones (cast,
//     played, discarded, cycled, pitched) or were revealed in it;
//   * (MTG_DUEL_NC_LANDMISS) p ended its latest turn t with no land played and cards in hand.
// The generative model (importance resampling, section 7.9.3): sample the opening 7 S from the admissible cards (the
// hidden pool plus M -- a public card that never came from the hand cannot have been in it), stratified by how many
// M cards it holds with the exact keep-free posterior of that count; bottom it with p's own bottoming table (O = the kept
// part); weight by p's keep policy on S (soft: kKeepEps when p's policy would have mulliganed it, never 0, because the
// model of p may be wrong); draw the d - |M \ O| private draws that stayed hidden uniformly from the rest of the pool; the
// hidden hand is hu of those cards (the extra ones were put back: Brainstorm, a face-down cast). One trial = one complete
// hidden hand with its weight; sample k takes the trial at low-discrepancy point k of the weight CDF, so the K joint
// samples are distinct draws from one posterior. With no keep information every weight is 1 and the hidden hand is
// exactly uniform over the pool (the exchangeability argument in 7.9.3), so the sampler only ever ADDS information.
#include <cstddef>
#include <cstdint>
#include <vector>

struct GameState;
struct Card;
struct MulliganProfile;

namespace nckeep
{
// Consumer switches: this thread's models of a hidden hand condition on the keep / the missed land drop. Set by the duel's
// InstallThreadSettings from the job's flags (Install below). False everywhere else: DeterminiseSample is unchanged.
inline thread_local bool t_keepcond = false;
inline thread_local bool t_landmiss = false;
inline thread_local bool t_unspent = false;   // idea-worlds A (MTG_DUEL_NC_UNSPENT)

// The lever readers (heurarm per job, else the env; coding-conventions.md): MTG_DUEL_NC_KEEPCOND and MTG_DUEL_NC_LANDMISS
// DEFAULT OFF (until their A/B), MTG_DUEL_NC_REVEALFIX DEFAULT ON (a modelling fix, duel-nc.md 7.9.1).
bool KeepCondFlag();
bool LandMissFlag();
bool RevealFixFlag();
// idea-worlds A (docs/design/duel-idea-worlds.md): MTG_DUEL_NC_UNSPENT, DEFAULT OFF until its A/B.
bool UnspentFlag();
// Installs t_keepcond / t_landmiss and the producer switches duelhook::t_track_keep / t_reveal_fix for a duel thread
// (`nc` = SideConfig::nc, `nc_known` = SideConfig::nc_known). Call after heurarm::t_arm is installed.
void Install(bool nc, bool nc_known);

// The keep policy's soft factor for a 7 that p's policy MULLIGANS, the bottoming factor for a sampled bottom that holds
// a card p has since played, and the missed-land-drop factor (7.6: "e.g. 0.1").
constexpr double kKeepEps = 0.05;
constexpr double kBottomEps = 0.05;
constexpr double kLandMissEps = 0.1;
constexpr int kDefaultTrials = 256;

// ---- idea-worlds A: THE UNSPENT-MANA FACTOR (docs/design/duel-idea-worlds.md; duel-nc.md 7.6) ----
// USER (duel-nc.md 7.6): "The only tricky thing that a real player does that I'm not sure we can fully include is the
// idea of 'if they had this they would have played it previously'." The evidence: p ended its latest own turn with
// `u` mana its untapped sources could still produce (Player::nc_unspent). A sampled hand holding an OLD card (in hand at
// that turn end, by the same draw-order reasoning as LANDMISS) that p could have cast then -- a nonland card castable at
// sorcery speed with mana value <= u (UnspentImplausible) -- gets the factor UnspentFactorFor(p's duel provider), once per
// hand (the calibration is per hand, below). Soft, never 0: p's policy does hold castable cards (EE's Opalescence before
// Presence, Merfolk's creatures for an Aether Vial), and the model of p may be wrong (a human side).
// THE CALIBRATION (logs/duel/ideas/worlds/implausible.py on the set10 + set11 self-play traces, 604 turn ends with u >= 1):
// the share of REAL hands holding such a card, p_r, against a UNIFORM hand of the same size from the unseen pool, p_u; the
// factor that turns the prior share into the posterior one is f = p_r (1 - p_u) / (p_u (1 - p_r)):
//   Midrange Burn 0.03 vs 0.44 -> 0.04 (floored to 0.05); Stompy 0.21 vs 0.62 -> 0.16; EE 0.25 vs 0.55 -> 0.27;
//   Cyclone 0.23 vs 0.33 -> 0.61; Merfolk 0.45 vs 0.54 -> 0.70 (Vial holds creatures). Other decks: kUnspentEpsDefault.
// MTG_DUEL_NC_UNSPENT_EPS_PCT (value-carrying) overrides the table for every deck (an A/B of the strength).
constexpr double kUnspentEpsDefault = 0.30;
constexpr double kUnspentEpsFloor = 0.05;
double UnspentFactorFor(const char* duel_name);
// The card test: a nonland card castable at sorcery speed (not an instant, no flash) whose mana value the unspent mana
// covers. Colours are not checked (the board at the turn end is not recorded; a conservative over-count for EE's W
// cards, stated in the doc). Pure.
inline bool UnspentImplausible(bool is_land, bool instant_speed, int mana_value, int unspent)
{
    return unspent > 0 && !is_land && !instant_speed && mana_value <= unspent;
}
// Player::nc_unspent's packing: 0 = none; else (1 + draws, at most 31) << 3 | min(unspent, 7). PackUnspent returns 0 when
// nothing was unspent or the draw count does not fit (the sampler then has no evidence, as today).
inline std::uint8_t PackUnspent(int priv_draws, int unspent)
{
    const int d1 = priv_draws + 1;
    if (unspent <= 0 || priv_draws < 0 || d1 > 31) { return 0; }
    return static_cast<std::uint8_t>((d1 << 3) | (unspent < 7 ? unspent : 7));
}
// `draws` = the private-entry count at the event (-1 = no evidence), `unspent` = the mana then (0 = none).
inline void UnpackUnspent(std::uint8_t v, int& draws, int& unspent)
{
    if (v == 0) { draws = -1; unspent = 0; return; }
    draws = (v >> 3) - 1;
    unspent = v & 7;
}

// The profile of the deck whose state `s` is (GameState::m_required_pieces points into it: HandleMulligan and the duel's
// AttachProfile stamp it). Null when no profile is attached.
const MulliganProfile* ProfileOf(const GameState& s);
// p's keep decision on the 7-card `hand` at `mulls` mulligans, exactly as AIEngine::HandleMulligan takes it for an engine
// side: the provider's keep floor, then the profile's stop_at, then KeepHand (the exhaustive table, the keep model or the
// static path). Null profile: keep.
bool ModelKeeps(const GameState& s, const MulliganProfile* prof, const std::vector<Card>& hand, int mulls, bool on_play);

// THE SAMPLER. `pool` = the hidden pool in DeterminiseSample's canonical order (hidden hand + library minus a known
// top), `known_hand` = the hand cards kept fixed, `unstamped` = hidden hand cards without Card::m_priv_hand (an entry
// route the bookkeeping does not see: the model falls back), `hu` = the hand cards to sample. On success `hand_idx` holds
// hu distinct indices into `pool` and the call returns true; false = take the uniform sample (no evidence recorded, a
// bookkeeping inconsistency, both flags off, or player != 0). Deterministic in (s, pool, seed, sample).
bool ConditionedHand(const GameState& s, int player, const std::vector<Card>& pool, const std::vector<Card>& known_hand,
                     int unstamped, std::size_t hu, std::uint64_t seed, int sample, std::vector<std::size_t>& hand_idx);

// Diagnostics (MTG_DUEL_NC_KEEPCOND_TRACE=1: a [nckeep] line per conditioned sample and a census at exit).
struct Census
{
    long long calls = 0, conditioned = 0, cache_hits = 0, fb_flags = 0, fb_noevidence = 0, fb_player = 0,
              fb_unstamped = 0, fb_negative = 0, fb_infeasible = 0, fb_zero = 0, trials = 0;
    double ess_sum = 0.0, keep_rate_sum = 0.0;
};
Census CensusSnapshot();
}   // namespace nckeep
