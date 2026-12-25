// ---- W3-MODAL (R8): THE REAL OPPONENT DECIDES ITS CHOICE IN A RESOLUTION ---------------------------------------------
// Included by DuelRunner.cpp inside namespace duel, after everything it uses (RespCtx, FovForecast, NcModelOf, FovSeed,
// FovK, HumanResponder) and before DuelSplit.inc (whose peers install it). docs/design/duel-control-response-
// architecture.md 3.5 ("Fact or Fiction. The decider is the OTHER player ... then the caster picks one of 2 piles. Both
// are choice nodes.") and U4 (the provider rule is the ORDER and the default, the searched split the admitted node).
//
// WHAT IT DOES. Package P8 (core/OpponentChoice.h) resolves Fact or Fiction, Intuition and Gifts Ungiven through ONE
// function, oppchoice::OpponentChooses, whose default is an ENVIRONMENT model (W0 adversarial, a static public-card
// evaluator), and it leaves a hook, t_real_pick, consulted only when the resolving state IS t_real_pick_state. In a duel
// the opponent is a real side, so on the caster's REAL resolution (the active side X resolving on its real state, on its
// own thread) the choice is the OTHER side's (Y's) decision, made here:
//   * a HUMAN Y is asked (decision types fof_separate / opp_choice_pick: one option per distinct split, the provider's
//     default first);
//   * an engine Y SEARCHES it on its own information: every option (name-multiset folded: two splits whose piles hold
//     the same names are one option -- a sound identity fold, design 3.8), each of the caster's results under it (Fact or
//     Fiction: either pile; Intuition / Gifts: the one result), applied to Y's MODEL of X (NcModelOf under Y's nc: X's
//     hidden hand and library sampled, never read; the revealed cards are public) and scored by the window scorer
//     (FovForecast, Y's whole-position forecast, K determinisations, priced at Y's own window budget over this
//     decision's leaves -- D4: the decision is Y's, so Y's settings). The caster takes the result worst for Y (min), Y
//     takes the option whose worst is best (max); ties keep the earlier option, and the options are in the provider
//     rule's ORDER (P8's AdversarialPick value: the rule's pick first), so the rule is the default and the tie-break.
//   * OUR pick (the caster's pile) is P8's: a cast-time searched pin (FOF_PILE_0 / 1) re-decided after the reveal by
//     AskBlindOutcome when the side plays blind; nothing changes here.
// Every copy -- X's own search, the rollouts, the window scorers -- keeps P8's prediction (the state is not the real one).
//
// THE ROUTES. In-process (RunDuel) and the emulating LocalPeer run the same search on the same RespCtx, so they agree.
// The true split (RemotePeer: Y in another process) has no message for it yet: X's process takes the provider default
// and records the named GAP `opp_choice_split` (the duel is not comparable) -- never a silent divergence. The message
// (`opp_choice`, nested in X's turn: the revealed cards, the options, X's export; Y's process runs this search on its
// scratch of X and replies the index) is owed with R4's `window_x_op` (the same nesting).
// NAMED DEFERRAL FOF-RESPONDER-CAST: an opponent-choice spell cast by the RESPONDER (W3-EOT's end-step Fact or Fiction)
// resolves in the responder's own state after the turn; its separator would be the ACTIVE side, which has no scorer of
// the responder's state yet. It keeps P8's prediction (stated in W3-EOT's report; R3's exchange makes it a choice node).
namespace
{
void NoteGap(const char* what);   // DuelSplit.inc (its unnamed namespace: the peers' gap counter)

bool ModalListHasOppChoice(const std::vector<Card>& mainboard)
{
#if MTG_W3_MODAL_OPPCHOICE
    for (const Card& c : mainboard)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && oppchoice::IsOppChoiceSpell(d->params)) { return true; }
    }
#else
    (void)mainboard;
#endif
    return false;
}

#if MTG_W3_MODAL_OPPCHOICE
// The names of result mask `m` (the revealed cards that go to the caster's hand), sorted.
std::string OppChoiceNames(const oppchoice::Query& q, std::uint32_t m, bool sorted)
{
    std::vector<std::string> names;
    for (std::size_t i = 0; i < q.revealed->size(); ++i)
    { if ((m >> i) & 1u) { names.push_back((*q.revealed)[i].m_name.str()); } }
    if (sorted) { std::sort(names.begin(), names.end()); }
    std::string k;
    for (const std::string& n : names) { k += (k.empty() ? "" : ", ") + n; }
    return k.empty() ? std::string("(nothing)") : k;
}

// THE IDENTITY KEY of option `o`: the name multiset of each of its results, the results unordered (the caster may take
// either pile, so the split {A, B} is the split {B, A}). Equal keys = the same play for both sides (the cards differ only
// in number): a sound fold.
std::string OppChoiceKey(const oppchoice::Query& q, std::size_t o)
{
    std::vector<std::string> parts;
    for (std::uint32_t m : q.options[o]) { parts.push_back(OppChoiceNames(q, m, true)); }
    std::sort(parts.begin(), parts.end());
    std::string key;
    for (const std::string& p : parts) { key += p; key += '#'; }
    return key;
}

std::string OppChoiceLabel(const oppchoice::Query& q, std::size_t o)
{
    const std::vector<std::uint32_t>& rs = q.options[o];
    if (rs.size() == 2) { return "pile A: " + OppChoiceNames(q, rs[0], false) + " | pile B: " + OppChoiceNames(q, rs[1], false); }
    return rs.empty() ? std::string("?") : "to their hand: " + OppChoiceNames(q, rs[0], false);
}

// The folded, ordered candidates (indices into q.options): the provider rule's ORDER -- P8's adversarial value (the
// caster's best result by the static evaluator), lowest first, so candidate 0 is the rule's own pick; ties keep the
// enumeration order (a function of the reveal order alone).
std::vector<int> OppChoiceCandidates(const oppchoice::Query& q)
{
    std::vector<int> cand;
    std::vector<std::string> keys;
    std::vector<long long> val(q.options.size(), 0);
    for (std::size_t o = 0; o < q.options.size(); ++o)
    {
        const std::string k = OppChoiceKey(q, o);
        if (std::find(keys.begin(), keys.end(), k) != keys.end()) { continue; }
        keys.push_back(k);
        cand.push_back(static_cast<int>(o));
        bool any = false;
        for (std::uint32_t m : q.options[o])
        {
            const long long v = oppchoice::OutcomeValue(*q.state, q.caster, *q.revealed, m);
            if (!any || v > val[o]) { val[o] = v; any = true; }
        }
    }
    std::stable_sort(cand.begin(), cand.end(), [&](int a, int b)
                     { return val[static_cast<std::size_t>(a)] < val[static_cast<std::size_t>(b)]; });
    return cand;
}

// Y's decision (see the head of this file). Returns an index into q.options.
int OppChoiceSearch(RespCtx& r, const oppchoice::Query& q)
{
    const std::vector<int> cand = OppChoiceCandidates(q);
    if (cand.empty()) { return -1; }
    if (cand.size() == 1) { return cand.front(); }
    const std::string what_s = q.source != nullptr ? q.source->card.m_name.str() : std::string("opponent choice");
    const char* what = what_s.c_str();
    if (HumanSide* const human = HumanResponder(&r))
    {
        HumanAsk a;
        const bool piles = std::string(q.site) == "opp_separates_piles";
        a.type = piles ? "fof_separate" : "opp_choice_pick";
        a.prompt = std::string(what) + (piles ? ": separate the revealed cards into two piles (your opponent takes one)"
                                               : ": choose for your opponent");
        a.active = q.state;   // the frame shows the caster's PUBLIC part only (the revealed cards are public)
        std::vector<int> nums;
        for (const Card& c : *q.revealed) { nums.push_back(c.m_number); }
        for (int o : cand) { a.options.push_back(HumanOption{ OppChoiceLabel(q, static_cast<std::size_t>(o)), nums }); }
        const int k = std::clamp(human->Ask(a), 0, static_cast<int>(cand.size()) - 1);
        return cand[static_cast<std::size_t>(k)];
    }
    // No scorer copies (a side that set none up): the provider rule, stated in the log.
    if (r.x_cfg == nullptr || !r.x_ai || r.y_cfg == nullptr || !r.y_ai || !r.y_st || r.x_given == nullptr)
    {
        if (r.log) { Trace("[duel-resp] job=%s gi=%d opponent choice %s: no scorer, the provider rule\n", r.job, r.gi, what); }
        return cand.front();
    }
    const GameState& real = *q.state;
    const std::uint64_t seed = FovSeed(r, real, 24, 0x4F50504348ull);   // "OPPCH"
    // Y's information set: its model of X (X's hidden zones sampled; the revealed cards are already out of the library).
    const GameState base = (r.y_cfg->nc || HumanActive(&r) != nullptr) ? NcModelOf(real, q.caster, seed) : real;
    const int kd = FovK(r);
    std::size_t leaves = 0;
    for (int o : cand) { leaves += q.options[static_cast<std::size_t>(o)].size(); }
    // This decision's leaves price each forecast (FovForecastMs); the window's per-leaf extras are not this decision's.
    // The scorer reads the CURRENT decision's context off the RespCtx (FovForecast): the seed of the responder's hidden
    // draws (win_seed), whether the probe's stack resolves first, the leaf's own owner ops / puts / after-resolve. Set for
    // THIS decision (the last window's values are stale here) and restored after, so the turn's later windows are
    // unchanged. resolve_stack_first: the probe is the caster's state INSIDE the opponent-choice spell's resolution (the
    // spell already popped, CR 608.2), so whatever is below it on the stack resolves before the rest of the phase, as in
    // the real ResolveStack (the after-cast window's rule).
    const int saved_fc = r.fc_n;
    const auto saved_ops = r.probe_owner_ops;
    const auto saved_added = r.probe_added_perms;
    const std::uint64_t saved_seed = r.win_seed;
    const bool saved_rsf = r.resolve_stack_first;
    const duelhook::AfterResolve saved_after = r.probe_after;
    r.fc_n = static_cast<int>(leaves);
    r.probe_owner_ops.clear();
    r.probe_added_perms.clear();
    r.win_seed = seed;
    r.resolve_stack_first = true;
    r.probe_after = duelhook::AfterResolve{};
    // FovForecast arms and then CLEARS the thread's after-resolve hook around each probe; this decision runs inside the
    // real resolution, where a window's real pending after-resolve (WP10e, an EtbTrigger option taken earlier this turn)
    // may still be armed for a spell below -- keep it.
    const duelhook::AfterResolve saved_t_after = duelhook::t_after_resolve;
    int best = -1;
    FovScore best_v;
    for (int o : cand)
    {
        FovScore worst;
        bool have = false;
        for (std::uint32_t m : q.options[static_cast<std::size_t>(o)])
        {
            FovScore sum;
            for (int d = 0; d < kd; ++d)
            {
                GameState probe = base;
                // W3-MODAL review: determinise the caster's hidden zones FIRST, then place the revealed cards. The
                // revealed cards are public (CR 701.20a / Fact or Fiction's "reveal"), but Determinise re-deals hand +
                // library together (the clairvoyant arm shuffles every hand card back in; the NC arm keeps only a
                // public-known hand card, which a Reveal entry is only under t_track_public), so placing them first let
                // the re-deal replace the very cards the options differ by -- every split would score the same.
                Determinise(probe, q.caster, FovDetSeed(seed, d));
                {
                    RevealLogPause pause;   // a probe's reveal is not the real game's
                    std::vector<Card> rv = *q.revealed;
                    oppchoice::PlaceRevealed(probe, q.caster, rv, m);
                }
                const FovScore f = FovForecast(r, probe, FovResumeAfter(probe), /*cast=*/false, d, /*combat_probe=*/false);
                if (d == 0) { sum = f; }
                else { sum.Add(f); }
            }
            if (!have || sum < worst) { worst = sum; have = true; }   // the caster takes what is worst for Y
        }
        if (best < 0 || best_v < worst) { best = o; best_v = worst; }   // ties keep the earlier (the rule's order)
    }
    r.fc_n = saved_fc;
    r.probe_owner_ops = saved_ops;
    r.probe_added_perms = saved_added;
    r.win_seed = saved_seed;
    r.resolve_stack_first = saved_rsf;
    r.probe_after = saved_after;
    duelhook::t_after_resolve = saved_t_after;
    if (r.log)
    {
        Trace("[duel-resp] job=%s gi=%d opponent choice %s: %s (searched %zu of %zu options, %zu leaves x%d)\n", r.job,
              r.gi, what, OppChoiceLabel(q, static_cast<std::size_t>(best)).c_str(), cand.size(), q.options.size(),
              leaves, kd);
    }
    return best;
}

int OppChoiceHook(void* owner, const oppchoice::Query& q)
{
    RespCtx* r = static_cast<RespCtx*>(owner);
    return r != nullptr ? OppChoiceSearch(*r, q) : -1;
}
// The true split (RemotePeer): no message yet -- the provider default, and the named gap.
int OppChoiceGapHook(void*, const oppchoice::Query& q)
{
    if (q.options.size() > 1) { NoteGap("opp_choice_split"); }
    return -1;
}
#endif

// On X's thread, for X's real turn. `remote`: the true split (Y is another process).
void ModalInstallSeparator(RespCtx* r, const GameState* x_real, bool remote)
{
#if MTG_W3_MODAL_OPPCHOICE
    oppchoice::t_real_pick = remote ? &OppChoiceGapHook : &OppChoiceHook;
    oppchoice::t_real_pick_owner = remote ? nullptr : r;
    oppchoice::t_real_pick_state = x_real;
#else
    (void)r; (void)x_real; (void)remote;
#endif
}
void ModalUninstallSeparator()
{
#if MTG_W3_MODAL_OPPCHOICE
    oppchoice::t_real_pick = nullptr;
    oppchoice::t_real_pick_owner = nullptr;
    oppchoice::t_real_pick_state = nullptr;
#endif
}
}  // namespace
