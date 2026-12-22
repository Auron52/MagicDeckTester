// THE NULL PROTOTYPE (H6 of docs/design/unified-mana-payment-solver.md §9.1): today's engine, wrapped as an IPaySolver
// under the name "engine" (MTG_MANA_SHADOW=engine).
//
//   * At a SITE shadow (H3) it returns the site's own answer, re-asked on copies (LineQuery::engine_site): the
//     harness self-test is 100% agreement at every site.
//   * Everywhere else (the H2 oracle shadow) it applies the query's plan on a copy with the engine's own payments
//     (TurnSolver::ApplyPlan, no hook): Payable when no action is dropped -- exactly the verdict the search scores
//     (the oracle's EngineReal::Full). Its certificate is EMPTY, which the H4 checker reads as "the engine's own
//     payments". Its oracle-shadow numbers are therefore today's baseline.
//   * A hand-built query with no plan: Unmodeled.
// It searches nothing extra, so it reports no ChoiceUse.
#include "Certificate.h"
#include "LineQuery.h"

namespace manasolve
{
namespace
{
class EngineSolver final : public IPaySolver
{
public:
    const char* Name() const override { return "engine"; }
    Verdict Solve(const LineQuery& q) override
    {
        Verdict v;
        if (q.steps.empty()) { v.kind = Verdict::Payable; return v; }
        if (q.engine_site)
        {
            std::vector<int> order;
            v.kind = q.engine_site(&order) ? Verdict::Payable : Verdict::Unpayable;
            if (v.kind == Verdict::Payable) { v.cert.order = std::move(order); }
            return v;
        }
        if (q.plan == nullptr || q.board == nullptr)
        {
            v.kind             = Verdict::Unmodeled;
            v.unmodeled_reason = "engine: no plan to apply";
            return v;
        }
        const CertCheck c = CheckScript(*q.board, *q.plan, q.pre_combat, {}, /*engine_payments=*/true);
        v.stats.leaves = 1;
        if (c.result == CertCheck::Dropped)
        {
            v.kind = Verdict::Unpayable;
            const std::string& d = !c.cast_drops.empty() ? c.cast_drops.front() : c.act_drops.front();
            for (std::size_t k = 0; k < q.steps.size(); ++k)
            { if (q.steps[k].action.card_name.str() == d) { v.fail_step = static_cast<int>(k); break; } }
        }
        else { v.kind = Verdict::Payable; }   // the engine's Full(): no drop (a line that dies still resolves)
        return v;
    }
};
}  // namespace

std::unique_ptr<IPaySolver> MakeEngineSolver() { return std::make_unique<EngineSolver>(); }

}  // namespace manasolve
