// MULLIGAN-KEEP CONDITIONING and the reveal-tracking fixes (src/duel/NcKeepCond.h; docs/design/duel-nc.md 7.9).
// USER 2026-12-26: "we should be taking mulligans into account. i.e. Your opponent wouldn't keep a terrible hand and hence
// you shouldn't expect to see one if they don't mulligan way down in cards ... In addition we should definitely be keeping
// track of revealed cards if we aren't already."
//
//   * Off (both flags) or no recorded keep: DeterminiseSample is byte-identical to the uniform sample.
//   * A side that kept 7 and drew nothing: its modelled hand is almost never one its keep policy mulligans.
//   * Consistency with public plays: the cards it has since played from that hand count toward the kept 7.
//   * The missed land drop: a hand that held a land through a turn with no land played is down-weighted.
//   * The bookkeeping: the kept hand is stamped, private draws counted, public entries clear the stamp.
//   * The reveal fixes: a seen top that is drawn stays known; Silvergill's revealed Merfolk; a shuffle forgets marks.
#include <doctest/doctest.h>

#include "ai/MulliganProfile.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HandEntry.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelWire.h"
#include "duel/NcKeepCond.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

namespace
{
void EnsureCardsKc()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardKc(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
bool IsLandKc(const Card& c)
{
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    return d != nullptr ? d->card.IsLand() : c.IsLand();
}
struct Flags
{
    bool canon, known, kc, lm, track, reveal;
    Flags(bool keepcond, bool landmiss)
        : canon(duel::t_nc_canon), known(duel::t_nc_known), kc(nckeep::t_keepcond), lm(nckeep::t_landmiss),
          track(duelhook::t_track_keep), reveal(duelhook::t_reveal_fix)
    {
        duel::t_nc_canon = true;
        duel::t_nc_known = true;
        nckeep::t_keepcond = keepcond;
        nckeep::t_landmiss = landmiss;
    }
    ~Flags()
    {
        duel::t_nc_canon = canon; duel::t_nc_known = known; nckeep::t_keepcond = kc; nckeep::t_landmiss = lm;
        duelhook::t_track_keep = track; duelhook::t_reveal_fix = reveal;
    }
};

// The modelled side is player 0 (its own state, as at every duel determinisation site): 40 cards, 10 lands. Its profile
// keeps a 7 with 2..5 lands (the static path; no curve check), so a uniform 7 is a mulligan about 41% of the time.
MulliganProfile& KcProfile()
{
    static MulliganProfile p = []
    {
        MulliganProfile q;
        q.min_lands = 2;
        q.max_lands = 5;
        q.min_playable = 0;
        q.curve_check = CurveCheck::None;
        q.stop_at = 4;
        return q;
    }();
    return p;
}
GameState KcState(int hand_n = 7)
{
    EnsureCardsKc();
    GameState s;
    s.active_player_index = 1;
    s.turn_number = 2;
    s.m_required_pieces = &KcProfile().required_pieces;
    static const char* kSpells[] = { "Lightning Bolt", "Llanowar Elves", "Goblin Guide" };
    std::vector<Card> deck;
    for (int i = 0; i < 40; ++i)
    { deck.push_back(i < 10 ? CardKc("Forest", 100 + i) : CardKc(kSpells[i % 3], 100 + i)); }
    // The real hand: 3 lands + 4 spells (a keep), stamped as the duel stamps a kept hand.
    std::vector<Card> hand = { deck[0], deck[1], deck[2], deck[10], deck[11], deck[12], deck[13] };
    std::vector<Card> lib;
    for (int i = 0; i < 40; ++i)
    { if (std::none_of(hand.begin(), hand.end(), [&](const Card& c) { return c.m_number == deck[i].m_number; })) { lib.push_back(deck[i]); } }
    Player& p = s.players[0];
    p.hand.assign(hand.begin(), hand.begin() + hand_n);
    for (int i = hand_n; i < 7; ++i) { lib.push_back(hand[static_cast<std::size_t>(i)]); }
    p.library.assign(lib.begin(), lib.end());
    for (Card& c : p.hand) { c.m_priv_hand = true; }
    p.nc_keep_info = 0x80;   // recorded, on the draw, 0 mulligans
    return s;
}
int Lands(const std::vector<Card>& v) { int n = 0; for (const Card& c : v) { n += IsLandKc(c) ? 1 : 0; } return n; }
std::vector<int> Nums(const std::vector<Card>& v) { std::vector<int> r; for (const Card& c : v) { r.push_back(c.m_number); } return r; }
}   // namespace

TEST_CASE("nckeep: off, or no recorded keep, is the uniform determinisation byte for byte")
{
    for (int k = 0; k < 4; ++k)
    {
        for (std::uint64_t seed : { 7ull, 77ull, 777ull })
        {
            GameState base = KcState();
            GameState a = base, b = base, c = base;
            { Flags f(false, false); duel::DeterminiseSample(a, 0, seed, k); }
            base.players[0].nc_keep_info = 0;   // the flag on, nothing recorded
            GameState d = base;
            { Flags f(true, true); duel::DeterminiseSample(d, 0, seed, k); }
            { Flags f(false, false); duel::DeterminiseSample(b, 0, seed, k); }
            CHECK(Nums(a.players[0].hand) == Nums(b.players[0].hand));
            CHECK(Nums(a.players[0].hand) == Nums(d.players[0].hand));
            (void)c;
        }
    }
}

TEST_CASE("nckeep: a side that kept 7 and drew nothing is almost never modelled with a hand its policy mulligans")
{
    int rej_on = 0, rej_off = 0, n = 0;
    for (std::uint64_t seed = 1; seed <= 300; ++seed)
    {
        for (int k = 0; k < 4; ++k)
        {
            GameState a = KcState(), b = KcState();
            { Flags f(true, false); duel::DeterminiseSample(a, 0, seed, k); }
            { Flags f(false, false); duel::DeterminiseSample(b, 0, seed, k); }
            REQUIRE(a.players[0].hand.size() == 7u);
            const int la = Lands(a.players[0].hand), lb = Lands(b.players[0].hand);
            rej_on += (la < 2 || la > 5) ? 1 : 0;
            rej_off += (lb < 2 || lb > 5) ? 1 : 0;
            ++n;
            if (seed == 5) { CHECK(nckeep::ModelKeeps(a, nckeep::ProfileOf(a), a.players[0].hand, 0, false) == (la >= 2 && la <= 5)); }
        }
    }
    MESSAGE("rejected hands: conditioned " << rej_on << "/" << n << ", uniform " << rej_off << "/" << n);
    CHECK(rej_off > n * 30 / 100);   // the uniform model: ~41% mulligans
    CHECK(rej_on < n * 8 / 100);     // conditioned: kKeepEps * 0.41 / (0.59 + ...) ~ 3.4%
    // Deterministic, and the hidden multiset is preserved.
    GameState x = KcState(), y = KcState();
    { Flags f(true, false); duel::DeterminiseSample(x, 0, 42, 2); duel::DeterminiseSample(y, 0, 42, 2); }
    CHECK(Nums(x.players[0].hand) == Nums(y.players[0].hand));
    std::vector<int> all = Nums(x.players[0].hand);
    for (std::size_t i = 0; i < x.players[0].library.size(); ++i) { all.push_back(x.players[0].library.RawAt(i).m_number); }
    std::sort(all.begin(), all.end());
    CHECK(all.size() == 40u);
    CHECK(std::adjacent_find(all.begin(), all.end()) == all.end());
}

TEST_CASE("nckeep: cards played since from the kept hand count toward it (consistency with public plays)")
{
    // It kept 7 and drew nothing, then cast two SPELLS from that hand (they are on the battlefield, marked): the five
    // still hidden held the kept hand's lands, so they almost always hold at least 2 lands.
    int ok = 0, n = 0, ok_off = 0;
    for (std::uint64_t seed = 1; seed <= 300; ++seed)
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            GameState s = KcState();
            Player& p = s.players[0];
            for (int i = 0; i < 2; ++i)
            {
                auto it = std::find_if(p.hand.begin(), p.hand.end(), [](const Card& c) { return !IsLandKc(c); });
                Permanent pm;
                pm.card = *it;
                pm.owner_index = 0;
                pm.controller_index = 0;
                s.battlefield.push_back(pm);
                p.hand.erase(it);
            }
            // A public card that never came from the hand (unmarked): cannot be in the kept 7.
            Card fetched = p.library.RawAt(0);
            p.library.erase(p.library.begin());
            Permanent fp;
            fp.card = fetched;
            fp.owner_index = 0;
            s.battlefield.push_back(fp);
            Flags f(pass == 0, false);
            duel::DeterminiseSample(s, 0, seed, 1);
            const int l = Lands(s.players[0].hand);
            REQUIRE(s.players[0].hand.size() == 5u);
            if (pass == 0) { ok += l >= 2 ? 1 : 0; ++n; } else { ok_off += l >= 2 ? 1 : 0; }
        }
    }
    MESSAGE(">= 2 lands among the 5 hidden: conditioned " << ok << "/" << n << ", uniform " << ok_off << "/" << n);
    CHECK(ok > n * 85 / 100);
    CHECK(ok_off < n * 75 / 100);
}

TEST_CASE("nckeep: a land held through a turn with no land played is down-weighted (MTG_DUEL_NC_LANDMISS)")
{
    // Kept 7 (no draws yet) and ended its turn with no land played: the hand held no land then (or it sandbagged).
    // Without the keep policy (KEEPCOND off) only the land factor acts.
    int with_land_on = 0, with_land_off = 0, n = 0;
    for (std::uint64_t seed = 1; seed <= 300; ++seed)
    {
        GameState a = KcState(), b = KcState();
        a.players[0].nc_landmiss = 1;   // at 0 private draws
        b.players[0].nc_landmiss = 1;
        { Flags f(false, true); duel::DeterminiseSample(a, 0, seed, 0); }
        { Flags f(false, false); duel::DeterminiseSample(b, 0, seed, 0); }
        with_land_on += Lands(a.players[0].hand) > 0 ? 1 : 0;
        with_land_off += Lands(b.players[0].hand) > 0 ? 1 : 0;
        ++n;
    }
    MESSAGE("hands holding a land: landmiss " << with_land_on << "/" << n << ", uniform " << with_land_off << "/" << n);
    CHECK(with_land_off > n * 80 / 100);   // 1 - C(30,7)/C(40,7) ~ 0.89
    CHECK(with_land_on < with_land_off * 6 / 10);
}

TEST_CASE("nckeep: the bookkeeping stamps the kept hand, counts private draws and clears on a public entry")
{
    EnsureCardsKc();
    GameState s;
    Player& p = s.players[0];
    EnterHand(s, 0, CardKc("Forest", 1), HandEntryReason::Draw);
    CHECK_FALSE(bool(p.hand.back().m_priv_hand));   // not tracking: nothing written
    CHECK(p.nc_priv_draws == 0);
    const bool saved = duelhook::t_track_keep;
    duelhook::t_track_keep = true;
    p.hand.clear();
    for (int i = 0; i < 7; ++i) { EnterHand(s, 0, CardKc("Forest", 10 + i), HandEntryReason::Opening); }
    CHECK_FALSE(bool(p.hand.back().m_priv_hand));   // an opening entry is not stamped until the keep
    StampKeptHand(p, 1, true);
    CHECK(p.nc_keep_info == (0x80 | 0x40 | 1));
    for (const Card& c : p.hand) { CHECK(bool(c.m_priv_hand)); }
    EnterHand(s, 0, CardKc("Forest", 30), HandEntryReason::DrawStep);
    EnterHand(s, 0, CardKc("Forest", 31), HandEntryReason::Dig);
    CHECK(p.nc_priv_draws == 2);
    CHECK(bool(p.hand.back().m_priv_hand));
    EnterHand(s, 0, CardKc("Forest", 32), HandEntryReason::Bounce);
    CHECK_FALSE(bool(p.hand.back().m_priv_hand));
    CHECK(p.nc_priv_draws == 2);
    p.lands_played_this_turn = 0;
    NoteTurnEndLandMiss(p);
    CHECK(p.nc_landmiss == 3);
    p.lands_played_this_turn = 1;
    p.nc_priv_draws = 5;
    NoteTurnEndLandMiss(p);
    CHECK(p.nc_landmiss == 3);   // a turn with a land played leaves the latest miss
    duelhook::t_track_keep = saved;
    // The wire carries the mark.
    Card c = CardKc("Forest", 40);
    c.m_priv_hand = true;
    CHECK(bool(duel::wire::CardFromJson(duel::wire::CardToJson(c)).m_priv_hand));
    CHECK(nckeep::ProfileOf(KcState()) == &KcProfile());
}

TEST_CASE("reveal fix: a top card the other side saw stays known when drawn; a shuffle forgets public marks")
{
    EnsureCardsKc();
    for (int fix = 0; fix < 2; ++fix)
    {
        GameState s;
        Player& p = s.players[0];
        std::vector<Card> lib;
        for (int i = 0; i < 10; ++i) { lib.push_back(CardKc("Forest", 200 + i)); }
        p.library.assign(lib.begin(), lib.end());
        // Worldly Tutor's revealed card on top (SpellEffects.cpp PerformTutor: marked, then inserted on top = known).
        Card top = CardKc("Goblin Guide", 300);
        top.m_public_known = true;
        p.library.insert(p.library.begin(), top);
        REQUIRE(p.library.KnownTopRun() >= 1);
        const bool st = duelhook::t_track_public, sr = duelhook::t_reveal_fix;
        duelhook::t_track_public = true;
        duelhook::t_reveal_fix = fix == 1;
        AttemptDrawIntoHand(s, 0, HandEntryReason::DrawStep);
        REQUIRE(p.hand.back().m_number == 300);
        // The Stompy__EE__00 Craterhoof. int10: ee-fix F3 (MTG_KNOWN_TOP_DRAW_PUBLIC, default ON) keeps a known top's
        // public mark by itself, so the card stays known in BOTH arms (HandEntry.h takes the union of F3 and G1).
        CHECK(bool(p.hand.back().m_public_known));
        // Silvergill Adept's cost: a Merfolk in hand becomes public (fix only).
        p.hand.push_back(CardKc("Silvergill Adept", 400));
        p.hand.push_back(CardKc("Silvergill Adept", 401));
        MarkRevealedForCost(s, 0, 400, "Merfolk");
        CHECK(bool(p.hand.back().m_public_known) == (fix == 1));
        CHECK_FALSE(bool(p.hand[p.hand.size() - 2].m_public_known));   // the cast card itself is not the revealed one
        // A shuffle forgets a stale mark.
        p.library.RawAt(3).m_public_known = true;
        p.library.Shuffle(5);
        bool any = false;
        for (std::size_t i = 0; i < p.library.size(); ++i) { any = any || p.library.RawAt(i).m_public_known; }
        CHECK(any == (fix == 0));
        duelhook::t_track_public = st;
        duelhook::t_reveal_fix = sr;
    }
}

TEST_CASE("nckeep: cost of one uncached trial set (reported, not gated)")
{
    // 200 determinisations on distinct seeds (every one a cache miss: T = 256 trials, a keep decision each) against 200
    // uniform ones: the difference is the sampler's cost per (uncached) decision. Reported for duel-nc.md 7.9.5.
    const GameState base = KcState();
    const auto t0 = std::chrono::steady_clock::now();
    for (std::uint64_t seed = 1; seed <= 200; ++seed) { GameState a = base; Flags f(true, false); duel::DeterminiseSample(a, 0, seed * 7919, 0); }
    const auto t1 = std::chrono::steady_clock::now();
    for (std::uint64_t seed = 1; seed <= 200; ++seed) { GameState a = base; Flags f(false, false); duel::DeterminiseSample(a, 0, seed * 7919, 0); }
    const auto t2 = std::chrono::steady_clock::now();
    const double on = std::chrono::duration<double, std::micro>(t1 - t0).count() / 200.0;
    const double off = std::chrono::duration<double, std::micro>(t2 - t1).count() / 200.0;
    MESSAGE("nckeep cost per uncached determinisation: conditioned " << on << " us, uniform " << off << " us");
    CHECK(on > 0.0);
}

// The cast's stack entry and the permanent it makes are rebuilt from the card definition (keeping m_number): the hand
// mark rides along, or a played card would drop out of M and its slot would read as a put-back (smoke 2026-12-27: m = 0
// on every line before the copy was added at the rebuild sites).
TEST_CASE("nckeep: a card cast from the kept hand keeps its hand mark on the battlefield")
{
    EnsureCardsKc();
    GameState s;
    const CardDefinition* d = CardDatabase::Instance().Lookup("Llanowar Elves");
    REQUIRE(d != nullptr);
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = d->card;
    e.source.m_number = 7;
    e.source.m_priv_hand = true;
    e.controller_index = 0;
    EffectHandler::Resolve(s, e, *d);   // the public dispatch (EnterBattlefield is private)
    REQUIRE(!s.battlefield.empty());
    CHECK(s.battlefield.back().card.m_number == 7);
    CHECK(bool(s.battlefield.back().card.m_priv_hand));
}

// SET8 FIX wwh-3 (logs/duel/s8fix-wwh.md; S8__Cyclone__Stompy__02 seq 29): a spell of the modelled side countered back to
// its hand (Remand) keeps its kept-hand mark (MTG_NCKEEP_RETURN_STAMP, default on). The window's pass leaf has the spell
// on the stack (marked, in M) and its Remand leaf has it back in the known hand: with the mark kept, both leaves draw the
// SAME hidden hand and library from the same determinisation seed (common random numbers), and no phantom put-back is
// invented. Before, the Remand leaf's M lost the card and every determinisation drew a different hand.
TEST_CASE("nckeep: a spell countered back to hand keeps its mark, so the window's leaves share one sample")
{
    for (std::uint64_t seed = 1; seed <= 60; ++seed)
    {
        GameState pass = KcState();
        Player& pp = pass.players[0];
        auto it = std::find_if(pp.hand.begin(), pp.hand.end(), [](const Card& c) { return !IsLandKc(c); });
        REQUIRE(it != pp.hand.end());
        const Card spell = *it;
        pp.hand.erase(it);
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = spell;   // cast from the kept hand: the mark rides along
        e.controller_index = 0;
        pass.stack.push_back(e);
        GameState remand = pass;
        remand.stack.clear();
        {
            const bool tk = duelhook::t_track_keep, tp = duelhook::t_track_public;
            duelhook::t_track_keep = true;
            duelhook::t_track_public = true;
            EnterHand(remand, 0, spell, HandEntryReason::Countered);
            duelhook::t_track_keep = tk;
            duelhook::t_track_public = tp;
        }
        const Card& back = remand.players[0].hand.back();
        CHECK(bool(back.m_priv_hand));       // provenance kept: it entered the hand privately once
        CHECK(bool(back.m_public_known));    // and the other side saw it come back
        Flags f(true, false);
        duel::DeterminiseSample(pass, 0, seed, 0);
        duel::DeterminiseSample(remand, 0, seed, 0);
        std::vector<int> rh = Nums(remand.players[0].hand);
        rh.erase(std::remove(rh.begin(), rh.end(), spell.m_number), rh.end());
        CHECK(Nums(pass.players[0].hand) == rh);
        std::vector<int> pl, rl;
        for (std::size_t i = 0; i < pass.players[0].library.size(); ++i) { pl.push_back(pass.players[0].library.RawAt(i).m_number); }
        for (std::size_t i = 0; i < remand.players[0].library.size(); ++i) { rl.push_back(remand.players[0].library.RawAt(i).m_number); }
        CHECK(pl == rl);
    }
}

TEST_CASE("nckeep: bounce / recur / countered keep the mark; a fresh public entry still clears it")
{
    EnsureCardsKc();
    GameState s;
    Player& p = s.players[0];
    const bool saved = duelhook::t_track_keep;
    duelhook::t_track_keep = true;
    for (HandEntryReason why : { HandEntryReason::Countered, HandEntryReason::Bounce, HandEntryReason::Recur })
    {
        Card marked = CardKc("Forest", 40);
        marked.m_priv_hand = true;
        EnterHand(s, 0, marked, why);
        CHECK(bool(p.hand.back().m_priv_hand));
        EnterHand(s, 0, CardKc("Forest", 41), why);   // never entered privately: no mark to keep
        CHECK_FALSE(bool(p.hand.back().m_priv_hand));
    }
    Card tutored = CardKc("Forest", 42);
    tutored.m_priv_hand = true;
    EnterHand(s, 0, tutored, HandEntryReason::Tutor);
    CHECK_FALSE(bool(p.hand.back().m_priv_hand));
    CHECK(p.nc_priv_draws == 0);   // none of these is a private draw
    duelhook::t_track_keep = saved;
}
