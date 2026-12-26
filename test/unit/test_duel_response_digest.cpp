// THE DUEL RESPONSE DIGEST (docs/design/duel-census-tier.md section 2). The census tier detects a change in how a deck
// played by its per-game play digest. Before this, a side's real decisions on the OTHER side's turn (a response window's
// choice, a block declaration, a Wave exile, a Force cast) reached no GameLogger, so a changed counter / Hexcatcher choice
// moved play with both digests unchanged (2026-12-25, docs/design/duel-sweep-s1-followups.md). Now the driver folds a
// half-turn's response record into the responder's digest (duel::FoldResponseRecord):
//   * the fold itself: an empty record folds nothing; a record is order- and content-sensitive;
//   * a real duel whose ONLY difference is the label of the window option the responder takes (identical effect on the
//     active side's state) now has a different responder digest, while the active side's digest is unchanged.
#include <doctest/doctest.h>

#include "ai/MulliganProfile.h"
#include "ai/duel/DuelBase.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/GoblinsDuel.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelRunner.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace
{
std::uint64_t Folded(const std::vector<std::string>& rec, std::uint64_t* rdigest_out = nullptr)
{
    GameLogger log{ /*digest_only=*/true };
    std::uint64_t rd = duel::kResponseDigestSeed;
    duel::FoldResponseRecord(log, rd, rec);
    if (rdigest_out != nullptr) { *rdigest_out = rd; }
    return log.Digest();
}

// A responder whose only action, after attackers, deals the active side 50 (the search takes it: it wins the game).
// Its LABEL is the test's lever: two labels, the same effect on the active state.
std::string g_rd_label = "unit: sacrificing itself";
class LabelResponder final : public DuelBase<GoblinsProvider>
{
public:
    using DuelBase<GoblinsProvider>::DuelBase;
    const char* DuelName() const override { return "UnitResponseDigest"; }
    unsigned DuelResponseWindows(const GameState&) const override
    { return duelhook::WindowBit(duelhook::Window::AfterAttackers); }
    void DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const override
    {
        if (c.window != duelhook::Window::AfterAttackers) { return; }
        duelresp::Option o;
        o.label = g_rd_label;
        o.resolve = [](GameState& a) { a.players[0].life -= 50; };
        o.answerable = false;
        out.push_back(o);
    }
};
}  // namespace

TEST_CASE("Duel response digest: the fold is empty-neutral, order-sensitive and content-sensitive")
{
    const GameLogger fresh{ /*digest_only=*/true };
    std::uint64_t rd = 0;
    CHECK(Folded({}, &rd) == fresh.Digest());   // nothing recorded: the play digest is untouched
    CHECK(rd == duel::kResponseDigestSeed);
    std::uint64_t r1 = 0, r2 = 0;
    const std::uint64_t d1 = Folded({ "win:after-attackers:unit: sacrificing itself", "msg:Life:0:-3:0:" }, &r1);
    const std::uint64_t d2 = Folded({ "win:after-attackers:unit: sacrificing Kumena's Speaker", "msg:Life:0:-3:0:" }, &r2);
    CHECK(d1 != d2);
    CHECK(r1 != r2);
    CHECK(d1 != fresh.Digest());
    CHECK(Folded({ "win:after-attackers:unit: sacrificing itself", "msg:Life:0:-3:0:" }) == d1);   // deterministic
    CHECK(Folded({ "msg:Life:0:-3:0:", "win:after-attackers:unit: sacrificing itself" }) != d1);   // order matters
    // String boundaries matter (the terminator byte): "ab"+"c" is not "a"+"bc".
    CHECK(Folded({ "ab", "c" }) != Folded({ "a", "bc" }));
}

TEST_CASE("Duel response digest: a different window choice with the same effect moves the responder's digest only")
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    const Decklist db = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Goblins/Goblins.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    const LabelResponder yb{ duelprov::OpponentProfile{} };
    auto run = [&](const std::string& label)
    {
        g_rd_label = label;
        duel::DuelConfig c;
        c.a.name = "A"; c.a.deck = &da; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = 100;
        c.b.name = "B"; c.b.deck = &db; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 201;
        c.b.provider = &yb;
        c.game_index = 0;
        c.max_turns = 15;
        c.job = "unit-response-digest";
        return duel::RunDuel(c);
    };
    const duel::DuelResult r1 = run("unit: sacrificing itself");
    const duel::DuelResult r2 = run("unit: sacrificing Kumena's Speaker");
    const duel::DuelResult r1b = run("unit: sacrificing itself");
    g_rd_label = "unit: sacrificing itself";
    REQUIRE(r1.winner == 2);   // the window's response won the game: the option was taken
    // The same game: same result, same active-side play.
    CHECK(r2.winner == r1.winner);
    CHECK(r2.round == r1.round);
    CHECK(r2.a_digest == r1.a_digest);
    // The responder's choice differs, so its digest does (both the folded play digest and the response digest alone).
    CHECK(r1.b_rdigest != duel::kResponseDigestSeed);
    CHECK(r2.b_rdigest != r1.b_rdigest);
    CHECK(r2.b_digest != r1.b_digest);
    // Deterministic.
    CHECK(r1b.b_digest == r1.b_digest);
    CHECK(r1b.b_rdigest == r1.b_rdigest);
    CHECK(r1b.a_digest == r1.a_digest);
}
