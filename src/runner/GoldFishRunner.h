#pragma once
#include "../deck/DeckLoader.h"
#include "../core/GameState.h"
#include "../ai/MulliganProfile.h"
#include <cstdint>
#include <filesystem>
#include <map>
#include <sstream>
#include <string>
#include <vector>

struct RunResult
{
    uint64_t seed          = 0;     // base seed used; pass to --seed to reproduce this run
    double average_win_turn = 0.0;  // mean over WINS only (internal / future 1v1)
    double avg_turns        = 0.0;  // THE goldfish metric: mean turn-to-win, unwon = max_turns+1
    int    games_won        = 0;
    int    games_played     = 0;
    std::vector<int> win_turns;  // per-game result; -1 = did not win within max_turns
    // "Infinite life" split (USER feature 2026-09-04, redesigned 2026-09-05; see
    // GameState::inf_life_turn): per-game turn the loop was proven (-1 = never), independent of
    // whether the game then converted the kill. NOT a win -- games_won / avg_turns above count
    // kills only; this is the separately-reported number the user asked for.
    std::vector<int> inf_life_turn;  // per-game proof turn; -1 = never went infinite
    int    games_inf_life = 0;
    // INFORMATIONAL (USER 2026-11-22): free turns (MTG_FREE_TURNS) and extra turns taken, summed over every game.
    // Printed beside avg by the --games summary only when nonzero; never read by the search or the GT.
    long long free_turns_total  = 0;
    long long extra_turns_total = 0;
};

// --force-mulligan / manifest "force_mulligan": "<count>:<n1,n2,...>" -> keep at <count> mulligans,
// bottoming those card NUMBERS (not hand indices). Skips a malformed token rather than failing --
// deliberate: a replay should not die on a stale spec.
//
// Lives here, in the core library, so the CLI (main.cpp) and the pooled batch runner share ONE
// implementation. Two parsers for one spec format is a real bug class: they drift, and the two
// routes then reconstruct DIFFERENT opening hands from the same recorded string -- which would be
// invisible, because each route looks self-consistent.
inline void ParseForcedMulliganSpec(const std::string& spec_in, int& count, std::vector<int>& bottom)
{
    const std::string spec = spec_in;
    const auto colon = spec.find(':');
    const int fcount = std::stoi(spec.substr(0, colon));
    std::vector<int> fbottom;
    if (colon != std::string::npos)
    {
        std::stringstream bs(spec.substr(colon + 1));
        std::string tok;
        while (std::getline(bs, tok, ',')) { if (!tok.empty()) { fbottom.push_back(std::stoi(tok)); } }
    }
    count  = fcount;
    bottom = std::move(fbottom);
}

// avg (turns): the goldfish success metric -- mean turn-to-win, where an unwon game (no lethal by
// max_turns) is scored as max_turns+1. Win/loss is never reported on its own: a goldfishing loss is
// an ARBITRARY horizon threshold, and reporting it makes readers treat it as the priority metric.
// Folding unwon games in at the horizon (max_turns+1) keeps it on the turn scale. Lower is better.
// This matches the long-standing convention (PlayOutWinTurn returns max_turns+1 for an unwon game).
inline double ComputeAvgTurns(const std::vector<int>& win_turns, int max_turns)
{
    if (win_turns.empty()) { return 0.0; }
    const double loss_turns = static_cast<double>(max_turns + 1);
    double sum = 0.0;
    for (int wt : win_turns) { sum += (wt > 0) ? static_cast<double>(wt) : loss_turns; }
    return sum / static_cast<double>(win_turns.size());
}

// PER-JOB deck numbering, so ONE pooled batch can run every combination of a comparison.
//
// The supplied-numbering mode (MTG_DECK_NUMBERING, see GoldFishRunner.cpp) is a process-wide static,
// which means one process can only ever BE one combination -- and each combination needs a DIFFERENT
// map. That would force one `mtg --batch` per combination, i.e. exactly the per-item loop CLAUDE.md
// forbids: every invocation pays its own load-imbalance tail and separate pools never share threads.
// Same problem, and the same fix, as valuearm::Arm (see ai/ValueArm.h).
//
// thread_local because a batch worker owns its thread for a whole job and the search does not spawn
// threads. nullptr (the default, and what Clear() restores) means "use the env static", so single
// runs, the regression harness and every pre-existing manifest stay byte-identical.
namespace decknumbering
{
inline thread_local const std::map<std::string, std::vector<int>>* t_map = nullptr;
inline void Clear() { t_map = nullptr; }
}

class GoldFishRunner
{
public:
    // base_seed + gameIndex is the seed for each individual game (seeding contract).
    // Caller is responsible for generating base_seed — use std::random_device for a
    // non-reproducible run, or a stored seed value to replay a previous run.
    // log_dir: if non-empty, write one JSON game log per game into that directory.
    // base_game_index: first game's index for spawn-pattern selection (game i uses
    //   pattern (base_game_index + i) % 10). Pass a non-zero value to replay a
    //   specific game from a larger run with the correct opponent board.
    RunResult Run(const Decklist& deck, int num_games, uint64_t base_seed, int max_turns = 8,
                  const MulliganProfile& profile = MulliganProfile::DefaultProfile(),
                  const std::filesystem::path& log_dir = {},
                  int base_game_index = 0,
                  int lookahead_depth = 0,
                  int timeout_ms = 0,
                  int num_threads = 0,    // 0 = use hardware_concurrency
                  // (bottoming is derived from lookahead_depth: on iff depth>0)
                  // Forced-mulligan replay (isolates PLAY from mulligan/bottoming): when
                  // forced_mull_count >= 0, every game keeps at exactly that many mulligans and
                  // bottoms exactly forced_bottom (by card m_number), reconstructing a recorded
                  // opening hand and letting the autonomous search play it out. Inert (<0) by
                  // default -- goldfish GT byte-identical when unset. Meaningful only for a single
                  // game (one spec), so pair with num_games==1 + --seed/--game-index.
                  int forced_mull_count = -1,
                  std::vector<int> forced_bottom = {});

    // Build the initial GameState for a single game with the given seed and global game index.
    // The index selects the passive opponent's 10-game land pattern; standalone probes without
    // an index use seed modulo 10 for a deterministic sample of the same pattern.
    static GameState SetupGame(const Decklist& deck, uint64_t seed, int game_index = -1,
                               bool legacy_passive_opponent_lands = false,
                               bool legacy_shared_shuffle_ordinal = false);

    // Stamp the deck-derived trait fields (uses_second_main, deck_feeds_combat, dependency
    // pulls, graveyard readers) and the env shuffle salts onto a GameState. SetupGame calls
    // this; every OTHER path that hand-builds a GameState (--scenario, --cast-order-report)
    // MUST call it too, or deck-gated machinery silently reads defaults -- the --scenario
    // harness missed uses_second_main for months, so the main-phase filter never fired in any
    // scenario fixture and a "both arms find the kill" proof was vacuous for the filtered arm.
    // The reachable-opponent rules probe supplies a temporary union of both decks. Its Aura/blinker
    // check must use the owned deck only: an opponent's Aura is not a legal target for our Felidar/Venser.
    static void StampDeckTraits(GameState& state, const Decklist& deck, bool check_owned_blinked_aura = true);
    // Setup-only expansion of rules presence/readers from the actually dealt
    // foreign hand/library pools. Never restamp an in-progress search state.
    static void StampReachableOpponentRules(GameState& state, const Decklist& own_deck);
    // Blood Sun's self-guard (docs/design/blood-sun-pipeline.md 2.4): "" when every land in the list has only mana or
    // GATED abilities, else the "[bloodsun] <card> has <param> ..." refusal StampDeckTraits prints before exiting.
    static std::string LandAbilityLossSelfGuard(const Decklist& deck);
    // Layer-4 land-type grant hard stops (non-plain mana land, or Islandize): empty when the list is safe.
    static std::string LandTypeGrantSelfGuard(const Decklist& deck, bool islandize);

    // Adds the opponent's blocker pattern for this game index (10-game cycle).
    // Exposed so diagnostics can reproduce the runner's per-game setup exactly.
    static void PopulateOpponentSpawns(GameState& state, int game_index);

    // Card numbering utilities — exposed for diagnostics.
    static std::map<std::string, std::vector<int>> BuildCardNumbering(const Decklist& deck);
    static void AssignCardNumbers(GameState& state,
                                   const std::map<std::string, std::vector<int>>& numbering);

    // True if the deck has any card whose value depends on the post-combat (second)
    // main phase — currently spectacle cards (combat damage unlocks the cheaper cost).
    // Such decks enable AIEngine::SetSearchPostCombat; everything else skips the
    // second main. Shared so the runner and analyzer enable it identically.
    static bool DeckUsesSecondMain(const Decklist& deck);
    // Deck-level input to the main-phase classifier: any attack-feeding card in the deck?
    // Stamped onto GameState::deck_feeds_combat by SetupGame (see the .cpp note).
    static bool DeckFeedsCombat(const Decklist& deck);

    // Does this deck WISH (fetch from outside the game)? Gates whether the sideboard is dealt as a
    // real per-game zone at all. Mainboard only -- a wish in the sideboard could never be cast.
    static bool DeckWishesFromSideboard(const Decklist& deck);

    // Aether Vial's charge ceiling: the deck's most common creature mana value, or 0 if the deck
    // holds no Vial. THE DECKLIST IS THE ONLY SOURCE -- see the StampDeckTraits note for why this
    // is no longer carried on MulliganProfile.
    static int DeckVialTargetMv(const Decklist& deck);

    // Deal the OUTSIDE-THE-GAME pool (Player::sideboard) for a wish deck or eligible Kaheera. SetupGame calls this;
    // every OTHER path that hand-builds a GameState (--scenario) MUST call it too, exactly as it
    // must call StampDeckTraits -- the same hole, and it bit for the same reason. Without it
    // players[0].sideboard is empty, so Living Wish resolves and fetches NOTHING, and a fixture
    // built to exercise a wish chain silently measures a whiff instead. No-op for every deck that
    // does not wish or select Kaheera, so it is safe to call unconditionally.
    static void DealWishPool(GameState& state, const Decklist& deck);

    // Can this deck mill / exile-from-library / discard the OPPONENT? Gates whether they are dealt
    // a library and opening hand at all (see core/OpponentDeck.h). Scans BOTH boards -- this deck's
    // only library-toucher is a SIDEBOARD card reachable off Living Wish.
    // `library_exile_attack` = false leaves out attack_exile_defender_top (Ulamog, the Ceaseless Hunger), which exiles
    // from the opponent's LIBRARY only -- for DeckLockNeedsLandStrip, whose certificate reads the opponent's HAND.
    static bool DeckTouchesOpponentZones(const Decklist& deck, bool library_exile_attack = true);
    // Tasha's Hideous Laughter reads mana values from a real opposing deck.
    static bool DeckMayLockOpponent(const Decklist& deck);
    // The reachable-lock certificate's precondition (freeturn::FreeTurnMayFollow, MTG_FREE_TURN_REACH): no card of the
    // deck can touch the opponent's hand or library, so its only route to a free turn is stripping every land.
    static bool DeckLockNeedsLandStrip(const Decklist& deck);
    // The after-turn land-count certificate's precondition (freeturn::FreeTurnMayFollowAfterTurn): every lock-trait
    // card of the deck (DeckMayLockOpponent's list) strips lands ONLY through an enter trigger (Acidic Slime) or is
    // Venser's -8 emblem, so during our end step a land can leave the opponent only through an entering permanent.
    static bool DeckLockIsEtbLandStripOnly(const Decklist& deck);
    // Flicker perf 16: every card the deck can play (main deck, plus the sideboard a wish can fetch) is
    // CardDefinition::postcombat_nokill_audited -- stamped as GameState::deck_postcombat_cannot_kill.
    static bool DeckPostCombatCannotKill(const Decklist& deck);
    static bool DeckUsesDiverseOpponentPool(const Decklist& deck);
    // Card-dependency-map closure (docs/design/card-dependency-map.md): which dependency
    // classes the main-phase classifier pulls to Main1 for this deck. Stamped onto
    // GameState::dep_enabler_main1 / dep_castpayoff_main1 by SetupGame.
    struct DependencyPulls
    {
        bool enabler_main1    = false;   // lifegain_to_loss enablers -> Main1
        bool castpayoff_main1 = false;   // verse_damage cast-payoffs -> Main1
    };
    static DependencyPulls DeriveDependencyPulls(const Decklist& deck);
    // Deck-level input to EOT dominance: WHICH projection of a graveyard this deck can observe
    // (GyReader bits). Stamped onto GameState::deck_gy_readers by SetupGame (see the .cpp note).
    static std::uint32_t DeckGraveyardReaders(const Decklist& deck);
};
