// ---- 6c. W3-X: END-OF-TURN X SPELLS AND THE OWN-INSTANT FAMILIES THE DRAFTS FOUND MISSING ------------------------------
// docs/design/control-decks-integration-plan-batch5.md section 1d (the W3-X row) and 2b (the W3-X package row: README-A
// shared core 2, README-B SC1, README-G E6; E52 / E53). Included by OpponentResponses.cpp INSIDE its anonymous
// namespace, after OwnActionWindows (every helper it uses is defined above the include point). Its own file so the
// sibling W3 packages' edits to OpponentResponses.cpp merge trivially (the OwnInstantWindow.inc precedent).
//
// WHAT WAS MISSING (E52). Every duel window rejected a printed-{X} instant on `has_x` (IsInstantBurn, IsInstantPairedBurn,
// IsInstantDraw, IsInstantTutor, EotVariableDrawCard, EotKindOf, IsModalCard). Those builders price a FIXED amount, so
// the rejection is right FOR THEM (an X spell through them would be an X = 0 cast). The X spells get their own families
// here, each with the X value a SEARCHED axis: one Option per X candidate (and per kick count / target set / draw target),
// never a picked X. The candidate sets are the GOLDFISH PROVIDER's for the same pool -- DecisionProvider::XCandidates,
// DrawXCandidates, MillXCandidates, PutTargetPolicy/PutTargetOk, OfferFailToFindPut -- asked on XCasterView (our own
// state with us as the active player, the opponent's library standing in at the active side's public size), so the duel
// and goldfish menus cannot drift (the W1-6 / W1-9 rows). Those calls are provider RESTRICTIONS (they order and narrow,
// never pick); MTG_UNPRUNED(XSpell / Tutor) opens them as in goldfish, and a HUMAN responder is offered every X 1..max
// (human play keeps every legal option; the duel menu has no follow-up x_value prompt, so each X is its own option).
// The largest payable X is found with the EXACT payment (Simulate on the real payer, binary search: payability is
// monotone in X), never the flat pool's optimism.
//
// THE FAMILIES (each card-driven from cards.json params, so every deck holding such a card gains it):
//   (1) XDrawOptions  -- Sphinx's Revelation (draw_x + draw_x_gain_life_x), Stroke of Genius (draw_x, a target player),
//       Drown in Dreams (modal TargetPlayerDrawsX / TargetPlayerMillsX, modal_mill_x_multiplier): one option per (mode,
//       target player, X). At the END STEP (draw-go: the same dominance section 6 states for a pure card-selection
//       spell). A draw that decks the active side NOW (X > its library: it loses at the next state-based check, CR
//       704.5b) is also offered after attackers / after blockers -- the lethal shot at any window, as burn's face shot.
//       Our draw / mill: resolve_own; the active side's draw / mill: resolve (its own state, player 0 there; R4's
//       window_x_op mirrors a draw, and the new `mill` op a mill, onto its real state under the split).
//   (2) XBurnOptions  -- Comet Storm (multikicker: K + 1 distinct targets, PerformMultiTargetXDamage), Explosion (X
//       damage + "target player draws X", the draw target searched), and any other single-target instant {X}
//       direct_damage: after attackers, after blockers, at the end step; the face at the end step or when the X is
//       lethal (any window), creatures per CreatureTargets (burn's own target rule and identity fold).
//   (3) XSweepOptions -- Starstorm (x_damage_all_creatures): after attackers, after blockers, at the end step; the sweep
//       resolves in the active state (our projections die there and cross back through the channel, Pyrohemia's route).
//   (4) XPutTutorOptions -- Whir of Invention, Chord of Calling (tutor_to_battlefield_single + tutor_mv_max_is_x): one
//       option per (distinct library name the card's own filter admits, X = its mana value; a larger X is the same fetch
//       for more mana, a dominance fold) -- plus E39's put IMPRINT axis (the decline and one variant per distinct legal
//       hand card) and the provider's fail-to-find variant. At the end step, and after attackers for a CREATURE fetch (a
//       flash blocker: this closes Chord's off-turn gap). It enters our state (resolve_own, its full enter cascade) and
//       its projection X's (PutResolve), the flash family's route.
//   (5) TokenInstantOptions -- Sprout Swarm (an instant whose resolution creates tokens, cast_creates_tokens): the plain
//       cast and the buyback face, after attackers when X attacked (a chump blocker) and at the end step; the S-LOOP twin
//       (W1-9's two-Anvil loop, BuybackTokenLoopIterationLive) at the end step.
//   (6) BastionOptions -- Karn's Bastion ({4},{T}: proliferate) at the end step: one option per (our-side menu rank x
//       their-side menu rank) of the shared ProliferateMenu, each side applied in its own state.
//   (7) FlashbackOwnOptions -- an own-state instant in our GRAVEYARD with flashback (Mystical Teachings; R7's end-step
//       flashback) at the end step: the classifier's instants (EotKindOf), paid at GraveyardCastSpellCost, exiled whether
//       it resolves or is countered (CR 702.34a).
//   (8) Frantic Search's UNTAP (P22's duel closure): the untap set is a searched variant of the end-step option
//       (OwnActionOptions (b) calls EotUntapVariants), applied to OUR lands in our state (resolve_own, the resolver's own
//       untap_pin) and to their PROJECTIONS in X's state (resolve), so a later priority in the same window can spend them.
//       Its discard pair is CastOwnInstant's put-back OwnerChoose (post_draw_discard derives put_back_from_hand) --
//       searched at the real resolution already; a human's pick now binds through the dig chooser (the discard chooser
//       is held off for that resolution, so the human is asked once).
//   (9) RE-PRIORITY (E52): at a DEEPER exchange node where we hold priority and nothing of ours or theirs is left above
//       the window's object (an own option resolved: CR 117.3b gave X priority, X passed), the own-action families are
//       offered again on the node's TRACKED state (OwnActionsAtRepriority, called from opresp::ExchangeMenu) -- before,
//       a deeper Y node offered counters only (R5's stated gap). Frantic Search -> Rewind is the motivating line: an
//       untap-on-resolve draw is also offered after a cast while we hold a counter (a WINDOW bit, EotUntapAfterCast).
//
// THE WINDOW CHOICES are statements, not prunes of an offered option (section 6's style): an option a family does not
// list in a window is listed in a later window that dominates it, as stated per family above. "Do nothing more" is the
// driver's pass, always offered at every node; nothing here can remove it.
//
// TERMINATION (DuelExchange.h 3.3): every option spends a card from hand or graveyard, a land's {T}, or mana. The one
// exception is a FREE buyback iteration of a loop card (two Anvils + a convoke body make Sprout Swarm cost nothing net):
// at a re-priority node such a buyback cast is not offered (t_xw_repriority) -- the S-LOOP twin at the root carries that
// line -- so an exchange can never cast it forever.

// Set while OwnActionsAtRepriority builds a deeper node's menu (TERMINATION above).
thread_local bool t_xw_repriority = false;

int XPipsOf(const CardDefinition& d) { return std::max(1, d.card.m_mana_cost.x_pips); }

// OUR state as the goldfish provider reads it for our own cast: we are the active player (its X / draw-X / mill-X
// candidate readers, the reducers' excess, the buyback-loop liveness all read the active player), and -- when X's state
// is given -- the opponent's library stands in at the ACTIVE side's size (the providers read only its size and
// opponent_library_dealt; its contents are never read).
GameState XCasterView(const GameState& own, const GameState* X)
{
    GameState v = own;
    v.active_player_index = 0;
    if (X != nullptr)
    {
        v.players[1].library = X->players[0].library;
        v.opponent_library_dealt = true;
        v.opponent_decked = false;
    }
    return v;
}

// THE PRICE OF AN X CAST at X = x (CR 601.2f): the caster's effective cost of `face` (WP-C1), plus X * x_pips generic,
// minus the reducers' excess the printed generic could not absorb (XSpellUnabsorbedReduction: Semblance Anvil on Whir's
// X), floored at 0 -- the goldfish XCastGenericDiscount's reducer part (Hinata's per-target discount is not modelled for
// these cards, W1-6's disclosure). `excess` is read once per card on XCasterView.
ManaCost XCostOf(const CardDefinition& face, const CardDefinition& printed, const GameState& own, int excess, int x)
{
    ManaCost c = EffectiveSpellCostFor(face, own, 0);
    c.generic += x * XPipsOf(printed);
    if (x > 0) { c.generic = std::max(0, c.generic - excess); }
    c.has_x = false;
    c.x_pips = 0;
    return c;
}

// IMPROVISE / CONVOKE BODIES for one cast (the goldfish ClassifyConvokeBodiesEx sets, OUR side, under the card's own
// rules). At the END STEP every body is free -- it untaps in our untap step before anything reads it, and no combat is
// left in X's turn -- so tapping a body instead of a land is a weak dominance (the land pays any later cost this window,
// the body only generic or its pip; a body with a LIVE mana ability is already excluded by the classification, the
// live-dork rule): bodies pay first, as many as the cost absorbs. In any other window a creature body is a potential
// BLOCKER (or a tapped one cannot block), so only a NONCREATURE body (an improvise artifact: its static ability does not
// care) pays there -- a stated window rule, not a pick: the lands-only payment is the other way to pay, and it is what is
// offered. Bodies whose projection is tapped or gone in X's state (`unusable`) are never used.
struct BodyTaps
{
    std::vector<int> nums;
    int green = 0, other = 0;
    Color pip = Color::Green;
};
BodyTaps PickBodies(const GameState& own, const CardDefinition& face, const ManaCost& cost,
                    const std::vector<int>& unusable, bool end_step)
{
    BodyTaps b;
    if (!face.params.convoke && !face.params.improvise) { return b; }
    const GameState v = XCasterView(own, nullptr);
    const ConvokeRules r = ConvokeRulesFor(face, /*post_combat_or_cleanup=*/true);
    b.pip = r.pip;
    const ConvokeClasses cc = ClassifyConvokeBodiesEx(v, 0, r);
    auto usable = [&](int n)
    {
        if (std::find(unusable.begin(), unusable.end(), n) != unusable.end()) { return false; }
        const int i = BfIndex(own, n);
        if (i < 0) { return false; }
        return end_step || !own.battlefield[static_cast<std::size_t>(i)].card.IsCreature();
    };
    std::vector<int> greens, others;
    for (const std::vector<int>* l : { &cc.free_green, &cc.atk_green }) { for (int n : *l) { if (usable(n)) { greens.push_back(n); } } }
    for (const std::vector<int>* l : { &cc.free_other, &cc.atk_other }) { for (int n : *l) { if (usable(n)) { others.push_back(n); } } }
    // The goldfish greedy assignment (TurnSolver's Chord fan): pip-coloured bodies cover the pips first, then other
    // bodies the generic, then the leftover pip-coloured bodies the generic.
    ManaCost c = cost;
    const int pips = *ConvokePipField(c, r.pip);
    const int g1 = std::min(static_cast<int>(greens.size()), pips);
    const int o1 = std::min(static_cast<int>(others.size()), c.generic);
    const int g2 = std::min(static_cast<int>(greens.size()) - g1, c.generic - o1);
    b.green = g1 + std::max(0, g2);
    b.other = o1;
    for (int i = 0; i < b.green; ++i) { b.nums.push_back(greens[static_cast<std::size_t>(i)]); }
    for (int i = 0; i < b.other; ++i) { b.nums.push_back(others[static_cast<std::size_t>(i)]); }
    return b;
}

// Tap the bodies (re-found by number; one no longer untapped fails the payment), reduce the cost by them, then the
// CastOwnInstantPay route (the mana by the exact payer, cast triggers, the card parked in our graveyard).
bool PayOwnWithBodies(GameState& g, int hn, ManaCost cost, const std::vector<int>& unusable, const BodyTaps& b)
{
    for (int n : b.nums)
    {
        const int i = BfIndex(g, n);
        if (i < 0 || g.battlefield[static_cast<std::size_t>(i)].tapped) { return false; }
        g.battlefield[static_cast<std::size_t>(i)].tapped = true;
    }
    ApplyConvokeReduction(cost, b.green, b.other, b.pip);
    return CastOwnInstantPay(g, hn, cost, unusable);
}

// The largest X in [0, cap] whose cast `pay_at(x)` succeeds on a copy of `own` (-1 when not even X = 0 pays). Payability
// is monotone in X (a larger X only adds generic), so a binary search over the exact payment.
int XMaxPayable(const GameState& own, int cap, const std::function<bool(GameState&, int)>& pay_at)
{
    auto ok = [&](int x)
    {
        const TapSpeculationScope spec;   // a query on a copy: no play events
        GameState g = own;
        return pay_at(g, x);
    };
    if (!ok(0)) { return -1; }
    int lo = 0, hi = std::max(0, cap);
    while (lo < hi)
    {
        const int mid = lo + (hi - lo + 1) / 2;
        if (ok(mid)) { lo = mid; } else { hi = mid - 1; }
    }
    return lo;
}

// An upper bound on any X we could pay: every mana the flat pool credits plus one per body, divided by the X pips.
int XCapOf(const GameState& own, const CardDefinition& d)
{
    int bodies = 0;
    for (const Permanent& p : own.battlefield) { if (p.controller_index == 0 && !p.tapped) { ++bodies; } }
    return (static_cast<int>(AvailableManaPool(own).Total()) + bodies + 1) / XPipsOf(d);
}

// The X candidates from a provider call, kept to 1..xmax (0 does nothing: dominated by pass), in provider order; a
// HUMAN responder gets every X 1..xmax.
std::vector<int> XKeep(const std::vector<int>& prov, int xmax, bool human)
{
    std::vector<int> out;
    if (human) { for (int x = 1; x <= xmax; ++x) { out.push_back(x); } return out; }
    for (int x : prov) { if (x >= 1 && x <= xmax && std::find(out.begin(), out.end(), x) == out.end()) { out.push_back(x); } }
    return out;
}

bool IsXInstant(const CardDefinition* d)
{ return d != nullptr && d->card.IsInstant() && !d->card.IsCreature() && d->card.m_mana_cost.has_x; }

// A spell's legacy cast option (the builder moves the card: card_number 0), with its X.
Option XSpellOption(const std::string& label, const CardDefinition* d, int hn, int x)
{
    Option o;
    o.label = label;
    o.spell_def = d;   // a spell: the active side's counterspells may answer it
    o.spell_number = hn;
    o.spell_x = x;     // E25: its stack mana value counts X (Spell Snare reads it)
    return o;
}

// ---- (1) X DRAW / MILL ------------------------------------------------------------------------------------------------
enum class XDrawKind : std::uint8_t { None, DrawX, ModalDrawMill };
XDrawKind XDrawKindOf(const CardDefinition* d)
{
    if (!IsXInstant(d)) { return XDrawKind::None; }
    if (d->tmpl == CardTemplate::DrawX) { return XDrawKind::DrawX; }
    const std::vector<ModalMode>& mm = d->params.modal_modes;
    if (mm.empty() || d->params.modal_choose_max != 1) { return XDrawKind::None; }
    for (ModalMode m : mm)
    { if (m != ModalMode::TargetPlayerDrawsX && m != ModalMode::TargetPlayerMillsX) { return XDrawKind::None; } }
    return XDrawKind::ModalDrawMill;
}

void XDrawOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const bool end = c.window == Window::EndStep;
    const bool combat = c.window == Window::AfterAttackers || c.window == Window::AfterBlockers;
    if (!end && !combat) { return; }
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        const XDrawKind kind = XDrawKindOf(d);
        if (kind == XDrawKind::None) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }   // copies: identical
        names.push_back(h.m_name.str());
        const int hn = h.m_number;
        const GameState view = XCasterView(own, &X);
        const int excess = XSpellUnabsorbedReduction(*d, view);
        const BodyTaps none;
        auto pay_at = [&](GameState& g, int x) { return PayOwnWithBodies(g, hn, XCostOf(*d, *d, own, excess, x), unusable, none); };
        const int xmax = XMaxPayable(own, XCapOf(own, *d), pay_at);
        if (xmax < 1) { continue; }
        const DecisionProvider& prov = ResolveProvider(view);
        const int own_lib = static_cast<int>(own.players[0].library.size());
        const int x_lib = static_cast<int>(X.players[0].library.size());
        const int mult = std::max(1, d->params.modal_mill_x_multiplier);
        // The (mode, target) rows: 0 = draw, 1 = mill; opp = the active side.
        struct Row { int mode; bool opp; };
        std::vector<Row> rows;
        if (kind == XDrawKind::DrawX)
        {
            rows.push_back(Row{ 0, false });
            if (d->params.draw_target_player || d->params.targeting == Targeting::Player) { rows.push_back(Row{ 0, true }); }
        }
        else
        {
            for (ModalMode m : d->params.modal_modes)
            {
                const int mode = m == ModalMode::TargetPlayerDrawsX ? 0 : 1;
                rows.push_back(Row{ mode, false });
                rows.push_back(Row{ mode, true });
            }
        }
        for (const Row& r : rows)
        {
            std::vector<int> xs;
            if (r.mode == 0)
            {
                xs = XKeep(prov.DrawXCandidates(view, *d, r.opp, xmax), xmax, c.human);
                if (r.opp && !c.human)
                {
                    // THE DUEL'S LETHAL-NOW X (CR 704.5b): the provider's minimal lethal X is the goldfish's
                    // (ForcedDrawLethalX = the whole library, lost at the NEXT draw). In the duel that hands the active
                    // side its library for the rest of its turn; one card more loses it at once. So the provider's
                    // lethal X also admits x_lib + 1 -- the same restriction read with the duel's timing, not a new
                    // pick (unpruned / human sets already hold every X).
                    const int lethal = opponentdeck::ForcedDrawLethalX(view);
                    if (lethal > 0 && std::find(xs.begin(), xs.end(), lethal) != xs.end() && x_lib + 1 <= xmax
                        && std::find(xs.begin(), xs.end(), x_lib + 1) == xs.end())
                    { xs.push_back(x_lib + 1); }
                }
                if (!r.opp)
                {
                    // An over-draw loses (CR 104.3c): never more than our library (the provider's own cap; a human too).
                    xs.erase(std::remove_if(xs.begin(), xs.end(), [own_lib](int x) { return x > own_lib; }), xs.end());
                }
            }
            else { xs = XKeep(prov.MillXCandidates(view, *d, r.opp, xmax), xmax, c.human); }
            for (int x : xs)
            {
                // THE WINDOW RULE: our own draw / mill and a non-lethal one at the active side wait for the end step; a
                // draw that decks the active side NOW (more than its library) is lethal at any window. A human: every
                // window this menu runs in.
                const bool lethal_now = r.opp && r.mode == 0 && x > x_lib;
                if (!end && !lethal_now && !c.human) { continue; }
                const bool gain = d->params.draw_x_gain_life_x;
                const std::string what = (r.mode == 0 ? "draw " : "mill ") + std::to_string(r.mode == 0 ? x : mult * x);
                Option o = XSpellOption(h.m_name.str() + " X=" + std::to_string(x) + " (" + (r.opp ? "they " : "you ")
                                        + what + (gain ? ", gain " + std::to_string(x) : std::string()) + ")", d, hn, x);
                const ManaCost cost = XCostOf(*d, *d, own, excess, x);
                const PayBody body = [hn, cost, unusable, none](GameState& g) { return PayOwnWithBodies(g, hn, cost, unusable, none); };
                GameState after;
                if (!Simulate(own, body, after)) { continue; }   // unpayable (the exact payment): not a legal action
                o.pay = Committed(body);
                o.pay_active = TapProjections(TapsOf(own, after));
                const int mode = r.mode;
                const bool opp = r.opp;
                // Sphinx's Revelation: "You gain X life and draw X cards" -- the life first (CR 608.2c), in the active
                // state where our life lives during its turn (burn's lifegain rider precedent); the draw in ours.
                if (opp || gain)
                {
                    o.resolve = [opp, mode, x, mult, gain](GameState& g)
                    {
                        if (gain && !g.players_cant_gain_life_this_turn) { g.players[1].life += x; }
                        if (!opp) { return; }
                        if (mode == 0) { TrickDraw(g, 0, x); }                  // the active side draws (player 0 there)
                        else { (void)MillPlayerLibrary(g, 0, mult * x); }      // ... or mills twice X
                    };
                }
                if (!opp)
                {
                    o.resolve_own = [mode, x, mult](GameState& g)
                    {
                        if (mode == 0) { (void)PerformDrawX(g, 0, /*target_opponent=*/false, x); }
                        else { (void)MillPlayerLibrary(g, 0, mult * x); }
                    };
                }
                out.push_back(std::move(o));
            }
        }
    }
}

// ---- (2) X BURN ----------------------------------------------------------------------------------------------------
bool IsXBurn(const CardDefinition* d)
{
    if (!IsXInstant(d) || d->tmpl != CardTemplate::DirectDamage || d->params.damage_divided) { return false; }
    const Targeting t = d->params.targeting;
    return t == Targeting::Any || t == Targeting::Creature || t == Targeting::Player;
}

// Every k-subset of `pool` (pool order, lexicographic), at most `cap` of them (a representation guard far past any board:
// the identity fold already merged interchangeable targets).
void Subsets(const std::vector<int>& pool, int k, std::size_t cap, std::vector<std::vector<int>>& out)
{
    std::vector<int> cur;
    std::function<void(std::size_t)> rec = [&](std::size_t from)
    {
        if (out.size() >= cap) { return; }
        if (static_cast<int>(cur.size()) == k) { out.push_back(cur); return; }
        for (std::size_t i = from; i < pool.size(); ++i)
        {
            cur.push_back(pool[i]);
            rec(i + 1);
            cur.pop_back();
        }
    };
    if (k >= 1 && k <= static_cast<int>(pool.size())) { rec(0); }
}
constexpr std::size_t kXwSetGuard = 4096;

void XBurnOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const bool end = c.window == Window::EndStep;
    const bool combat = c.window == Window::AfterAttackers || c.window == Window::AfterBlockers;
    if (!end && !combat) { return; }
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsXBurn(d)) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
        names.push_back(h.m_name.str());
        const int hn = h.m_number;
        const CardParams& pp = d->params;
        const GameState view = XCasterView(own, &X);
        const DecisionProvider& prov = ResolveProvider(view);
        const int excess = XSpellUnabsorbedReduction(*d, view);
        const bool comet = pp.multikick_extra_targets && pp.multikicker_cost.has_value();
        const bool explosion = pp.cast_draw_equals_x;
        const int own_lib = static_cast<int>(own.players[0].library.size());
        const bool face_ok = pp.targeting == Targeting::Any || pp.targeting == Targeting::Player;
        const bool crt_ok = pp.targeting == Targeting::Any || pp.targeting == Targeting::Creature;
        const BodyTaps none;
        for (int k = 0; k <= (comet ? kMaxMultikick : 0); ++k)
        {
            const CardDefinition* face = k > 0 ? KickedFaceFor(*d, true, k) : d;
            if (face == nullptr) { break; }
            auto pay_at = [&](GameState& g, int x) { return PayOwnWithBodies(g, hn, XCostOf(*face, *d, own, excess, x), unusable, none); };
            const int xmax = XMaxPayable(own, XCapOf(own, *d), pay_at);
            if (xmax < 1) { break; }   // a larger kick count costs more still
            std::vector<int> xs = XKeep(prov.XCandidates(view, *d, xmax), xmax, c.human);
            if (explosion && !c.human)
            {
                // Goldfish's Explosion axis (TurnSolver): our draw takes XCandidates capped at our library, theirs
                // DrawXCandidates (the deck-out). Their union, each tagged below by the draw targets it admits.
                for (int x : XKeep(prov.XCandidates(view, *d, std::min(xmax, own_lib)), xmax, false))
                { if (std::find(xs.begin(), xs.end(), x) == xs.end()) { xs.push_back(x); } }
                for (int x : XKeep(prov.DrawXCandidates(view, *d, true, xmax), xmax, false))
                { if (std::find(xs.begin(), xs.end(), x) == xs.end()) { xs.push_back(x); } }
            }
            const std::vector<int> self_xs = explosion ? XKeep(prov.XCandidates(view, *d, std::min(xmax, own_lib)), xmax, c.human)
                                                       : std::vector<int>{};
            const std::vector<int> opp_xs = explosion ? XKeep(prov.DrawXCandidates(view, *d, true, xmax), xmax, c.human)
                                                      : std::vector<int>{};
            for (int x : xs)
            {
                std::vector<int> targets;   // 0 = X's face
                if (face_ok && (end || c.human || x >= X.players[0].life)) { targets.push_back(0); }   // lethal: any window
                if (crt_ok) { for (int n : CreatureTargets(c, x, false)) { targets.push_back(n); } }
                std::vector<std::vector<int>> sets;
                Subsets(targets, k + 1, kXwSetGuard, sets);
                // Explosion's draw targets for this X: 0 = we draw, 1 = they draw.
                std::vector<int> draws{ -1 };
                if (explosion)
                {
                    draws.clear();
                    if (x <= own_lib && std::find(self_xs.begin(), self_xs.end(), x) != self_xs.end()) { draws.push_back(0); }
                    if (std::find(opp_xs.begin(), opp_xs.end(), x) != opp_xs.end()) { draws.push_back(1); }
                }
                const ManaCost cost = XCostOf(*face, *d, own, excess, x);
                const PayBody body = [hn, cost, unusable, none](GameState& g) { return PayOwnWithBodies(g, hn, cost, unusable, none); };
                GameState after;
                if (!Simulate(own, body, after)) { continue; }
                for (const std::vector<int>& set : sets)
                {
                    for (int dt : draws)
                    {
                        std::string tl;
                        for (int t : set) { tl += (tl.empty() ? "" : ", ") + (t == 0 ? std::string("face") : NameOf(X, t)); }
                        Option o = XSpellOption(h.m_name.str() + (k > 0 ? " (kicked x" + std::to_string(k) + ")" : std::string())
                                                + " X=" + std::to_string(x) + " -> " + tl
                                                + (dt == 0 ? " (you draw)" : dt == 1 ? " (they draw)" : ""), d, hn, x);
                        for (int t : set) { if (t != 0) { o.target_numbers.push_back(t); } }
                        o.pay = Committed(body);
                        o.pay_active = TapProjections(TapsOf(own, after));
                        const CardDefinition* dd = d;
                        const std::string pin = CometStormEncodePin(set);
                        const bool multi = comet;
                        o.resolve = [dd, x, set, pin, multi, dt](GameState& g)
                        {
                            if (multi) { (void)PerformMultiTargetXDamage(g, 1, *dd, x, pin); }
                            else
                            {
                                const int t = set.front();
                                // Its damage target gone: no damage (CR 608.2b); Explosion's player target still draws.
                                if (t == 0 || BfIndex(g, t) >= 0) { (void)DealPermanentAbilityDamage(g, 1, *dd, x, t, /*ask_human=*/false); }
                            }
                            if (dt == 1) { TrickDraw(g, 0, x); }   // Explosion: the active side draws X (player 0 there)
                        };
                        if (dt == 0) { o.resolve_own = [x](GameState& g) { (void)PerformDrawX(g, 0, false, x); }; }
                        o.remap_spell_targets = true;
                        out.push_back(std::move(o));
                    }
                }
            }
        }
    }
}

// ---- (3) X SWEEP -----------------------------------------------------------------------------------------------------
void XSweepOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    if (c.window != Window::EndStep && c.window != Window::AfterAttackers && c.window != Window::AfterBlockers) { return; }
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsXInstant(d) || !d->params.x_damage_all_creatures) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
        names.push_back(h.m_name.str());
        const int hn = h.m_number;
        const GameState view = XCasterView(own, &X);
        const int excess = XSpellUnabsorbedReduction(*d, view);
        const BodyTaps none;
        auto pay_at = [&](GameState& g, int x) { return PayOwnWithBodies(g, hn, XCostOf(*d, *d, own, excess, x), unusable, none); };
        const int xmax = XMaxPayable(own, XCapOf(own, *d), pay_at);
        if (xmax < 1) { continue; }
        // Goldfish's Starstorm axis: GenericProvider::XCandidates returns every X 1..max for x_damage_all_creatures (X
        // decides which of OUR creatures survive and what mana is left).
        for (int x : XKeep(ResolveProvider(view).XCandidates(view, *d, xmax), xmax, c.human))
        {
            const ManaCost cost = XCostOf(*d, *d, own, excess, x);
            const PayBody body = [hn, cost, unusable, none](GameState& g) { return PayOwnWithBodies(g, hn, cost, unusable, none); };
            GameState after;
            if (!Simulate(own, body, after)) { continue; }
            Option o = XSpellOption(h.m_name.str() + " X=" + std::to_string(x) + " (each creature)", d, hn, x);
            o.pay = Committed(body);
            o.pay_active = TapProjections(TapsOf(own, after));
            const CardDefinition* dd = d;
            o.resolve = [dd, x](GameState& g) { PerformDamageAllCreatures(g, 1, *dd, x); };
            o.remap_spell_targets = true;
            out.push_back(std::move(o));
        }
    }
}

// ---- (4) INSTANT PUT-TUTORS (Whir of Invention, Chord of Calling) -------------------------------------------------------
bool IsInstantPutTutor(const CardDefinition* d)
{
    return IsXInstant(d) && d->params.tutor_to_battlefield_single && d->params.tutor_mv_max_is_x
        && d->params.targeting == Targeting::None;
}

// RESOLVE an instant put-tutor (or any own instant whose resolution reads only its X and pin) in our state: the card
// back off the graveyard (CastOwnInstantPay parked it there), the real resolver with the cast's X and pin (the tutored
// name, maybe its "@IM<n>" imprint carrier, or kTutorDeclineTarget), which files it again.
void ResolveOwnPinned(GameState& g, int hn, int x, const std::string& pin, const CardDefinition& face, bool human)
{
    const HumanResolutionScope human_scope(human);
    Player& me = g.players[0];
    auto it = std::find_if(me.graveyard.rbegin(), me.graveyard.rend(), [hn](const Card& c) { return c.m_number == hn; });
    if (it == me.graveyard.rend()) { return; }
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    if (face.card.m_name == it->m_name) { e.source = *it; }
    else { e.source = face.card; e.source.m_number = hn; }   // a kicked / buyback face carries the physical card's number
    e.controller_index = 0;
    e.chosen_x = x;
    if (!pin.empty()) { e.tutor_target = pin; }
    me.graveyard.erase(std::next(it).base());
    (void)EffectHandler::Resolve(g, e, face);
    ResolveOwnStack(g);   // its enter cascade's triggers that used our stack
}

void XPutTutorOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const bool end = c.window == Window::EndStep;
    const bool attacked = c.site != nullptr && c.site->atk_idx != nullptr && !c.site->atk_idx->empty();
    const bool blocker_window = c.window == Window::AfterAttackers && attacked;
    if (!end && !blocker_window) { return; }
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsInstantPutTutor(d)) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
        names.push_back(h.m_name.str());
        const int hn = h.m_number;
        const GameState view = XCasterView(own, &X);
        const DecisionProvider& prov = ResolveProvider(view);
        DecisionProvider::PutPolicy pol = prov.PutTargetPolicy(view, 0);
        if (c.human || DecisionUnpruned(UnprunedGate::Tutor)) { pol.narrow = false; }   // search-only narrowing
        const int excess = XSpellUnabsorbedReduction(*d, view);
        const bool human = c.human;
        // The fetch rows: (pin, X, label, creature?) -- one per distinct legal library name at X = its mana value, the
        // imprint variants of a hand-imprint target, and the provider's fail-to-find row (X = 0, find nothing).
        struct Row { std::string pin; int x; std::string label; bool creature; };
        std::vector<Row> rows;
        std::vector<std::string> seen;
        for (const Card& lc : own.players[0].library)
        {
            const CardDefinition* ld = Def(lc);
            const Card& lcard = ld != nullptr ? ld->card : lc;
            if (!TutorPutTargetMatches(lcard, d->params)) { continue; }
            if (pol.narrow && (ld == nullptr || !prov.PutTargetOk(pol, *ld))) { continue; }
            const std::string nm = lc.m_name.str();
            if (std::find(seen.begin(), seen.end(), nm) != seen.end()) { continue; }
            seen.push_back(nm);
            const int x = lcard.m_mana_cost.ManaValue();
            const bool crt = lcard.IsCreature();
            if (ld != nullptr && HasHandImprint(ld->params))
            {
                rows.push_back(Row{ ImprintPutChoicePin(nm, 0), x, nm, crt });
                std::vector<std::string> imp;
                for (const Card& hc : own.players[0].hand)
                {
                    if (hc.m_number == hn || hc.m_is_staged) { continue; }
                    const CardDefinition* hd = Def(hc);
                    if (hd == nullptr || !ImprintFromHandLegal(ld->params, *hd)) { continue; }
                    if (std::find(imp.begin(), imp.end(), hc.m_name.str()) != imp.end()) { continue; }
                    imp.push_back(hc.m_name.str());
                    rows.push_back(Row{ ImprintPutChoicePin(nm, hc.m_number), x, nm + " imprinting " + hc.m_name.str(), crt });
                }
                continue;
            }
            rows.push_back(Row{ nm, x, nm, crt });
        }
        if (end && (human || prov.OfferFailToFindPut(view, *d))) { rows.push_back(Row{ kTutorDeclineTarget, 0, "nothing", false }); }
        for (const Row& r : rows)
        {
            // After attackers only a CREATURE fetch (the blocker); anything else waits for the end step (it acts on
            // nothing in X's turn, and the end step holds the most information and mana).
            if (!end && !r.creature) { continue; }
            const ManaCost cost = XCostOf(*d, *d, own, excess, r.x);
            const BodyTaps b = PickBodies(own, *d, cost, unusable, end);
            const PayBody body = [hn, cost, unusable, b](GameState& g) { return PayOwnWithBodies(g, hn, cost, unusable, b); };
            GameState after;
            if (!Simulate(own, body, after)) { continue; }
            Option o = XSpellOption(h.m_name.str() + " X=" + std::to_string(r.x) + " -> " + r.label, d, hn, r.x);
            o.pay = Committed(body);
            o.pay_active = TapProjections(TapsOf(own, after));
            const CardDefinition* dd = d;
            const int x = r.x;
            const std::string pin = r.pin;
            o.resolve_own = [hn, x, pin, dd, human](GameState& g) { ResolveOwnPinned(g, hn, x, pin, *dd, human); };
            GameState resolved = after;
            {
                const RevealLogPause pause;   // the dry run is no real event
                o.resolve_own(resolved);
            }
            o.resolve = PutResolve(own, resolved, -1, false);   // the put permanent's projection (a blocker after attackers)
            out.push_back(std::move(o));
        }
    }
}

// ---- (5) INSTANT TOKEN MAKERS (Sprout Swarm) ---------------------------------------------------------------------------
bool IsInstantTokenMaker(const CardDefinition* d)
{
    return d != nullptr && d->card.IsInstant() && !d->card.IsCreature() && !d->card.m_mana_cost.has_x
        && d->params.cast_creates_tokens > 0 && d->params.targeting == Targeting::None && !IsLibraryTutor(d->params)
        && d->params.modal_modes.empty();
}

void TokenInstantOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const bool end = c.window == Window::EndStep;
    const bool attacked = c.site != nullptr && c.site->atk_idx != nullptr && !c.site->atk_idx->empty();
    if (!end && !(c.window == Window::AfterAttackers && attacked)) { return; }   // a chump blocker, or untaps with us
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsInstantTokenMaker(d)) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
        names.push_back(h.m_name.str());
        const int hn = h.m_number;
        const bool human = c.human;
        const CardDefinition* bb = d->params.kicker_is_buyback ? KickedFaceFor(*d, true, 0) : nullptr;
        for (int kicked = 0; kicked <= (bb != nullptr ? 1 : 0); ++kicked)
        {
            const CardDefinition* face = kicked ? bb : d;
            const ManaCost cost = EffectiveSpellCostFor(*face, own, 0);
            const BodyTaps b = PickBodies(own, *face, cost, unusable, end);
            // TERMINATION: a FREE buyback iteration of a loop card is not re-offered at a re-priority node (the S-LOOP
            // twin below carries that line).
            if (kicked && t_xw_repriority && BuybackTokenLoopCard(*d))
            {
                int lg = 0, lo = 0;
                if (BuybackTokenLoopIterationLive(XCasterView(own, nullptr), 0, *d, lg, lo)) { continue; }
            }
            const PayBody body = [hn, cost, unusable, b](GameState& g) { return PayOwnWithBodies(g, hn, cost, unusable, b); };
            GameState after;
            if (!Simulate(own, body, after)) { continue; }
            Option o = XSpellOption(h.m_name.str() + (kicked ? " (buyback)" : ""), d, hn, 0);
            o.pay = Committed(body);
            o.pay_active = TapProjections(TapsOf(own, after));
            o.resolve_own = [hn, face, human](GameState& g) { ResolveOwnPinned(g, hn, 0, std::string(), *face, human); };
            GameState resolved = after;
            {
                const RevealLogPause pause;
                o.resolve_own(resolved);
            }
            o.resolve = PutResolve(own, resolved, -1, false);   // the token's projection (it can block after attackers)
            // THE S-LOOP TWIN (W1-9, Q-B5-12), at the end step: after one buyback cast resolved, is a FREE iteration live
            // (BuybackTokenLoopIterationLive: total cost 0, or 1 paid by one free body)? Then one more option, the
            // whole loop: K casts (the goldfish cap, BuybackTokenLoopCap, read on the active side's real life and
            // blockers), each re-checked live on the board as it stands (ApplyBuybackTokenLoop, the goldfish driver).
            // The loop is ONE answerable object here (a counter on the first cast stops it; a stated approximation of K
            // separately answerable casts). The single casts stay on the menu beside it.
            if (kicked && end && !t_xw_repriority && BuybackTokenLoopCard(*d))
            {
                GameState probe = XCasterView(resolved, nullptr);
                int lg = 0, lo = 0;
                if (BuybackTokenLoopIterationLive(probe, 0, *d, lg, lo))
                {
                    const int k_cap = BuybackTokenLoopCap(X, 1);
                    Option l = o;
                    l.label = h.m_name.str() + " (buyback loop, up to " + std::to_string(k_cap) + " casts)";
                    const CardDefinition* dd = d;
                    l.resolve_own = [hn, face, dd, human, k_cap](GameState& g)
                    {
                        ResolveOwnPinned(g, hn, 0, std::string(), *face, human);
                        const int was = g.active_player_index;
                        g.active_player_index = 0;   // the goldfish liveness / reducers read the active player
                        (void)ApplyBuybackTokenLoop(g, 0, *dd, k_cap - 1, [&g, hn, face](int, int)
                        {
                            Player& me = g.players[0];
                            auto it = std::find_if(me.hand.begin(), me.hand.end(), [hn](const Card& x) { return x.m_number == hn; });
                            if (it == me.hand.end()) { return; }
                            const Card card = *it;
                            me.hand.erase(it);
                            ++g.spells_cast_this_turn;
                            {
                                const duelhook::OffTurnOwnCastScope offturn;
                                FireOnCastTriggers(g, *face, 0);
                                ResolveOwnStack(g);
                            }
                            me.graveyard.push_back(card);
                            ResolveOwnPinned(g, hn, 0, std::string(), *face, false);
                        });
                        g.active_player_index = was;
                    };
                    GameState looped = after;
                    {
                        const RevealLogPause pause;
                        l.resolve_own(looped);
                    }
                    l.resolve = PutResolve(own, looped, -1, false);
                    out.push_back(std::move(l));
                }
            }
            out.push_back(std::move(o));
        }
    }
}

// ---- (6) KARN'S BASTION: END-STEP PROLIFERATE --------------------------------------------------------------------------
// One side's proliferate candidates as stable keys: a permanent by card number (> 0), a player as -(index + 1).
std::vector<int> ProlifKeys(const GameState& s, const std::vector<ProliferateCand>& cands, const std::vector<int>& idx)
{
    std::vector<int> out;
    for (int i : idx)
    {
        const ProliferateCand& pc = cands[static_cast<std::size_t>(i)];
        out.push_back(pc.bf >= 0 ? s.battlefield[static_cast<std::size_t>(pc.bf)].card.m_number : -(pc.player + 1));
    }
    return out;
}
// The candidates of one SIDE of `s`: permanents controlled by `side` and the player `side`.
std::vector<ProliferateCand> ProlifSide(const GameState& s, int side)
{
    std::vector<ProliferateCand> out;
    for (const ProliferateCand& pc : ProliferateCandidates(s))
    {
        if (pc.bf >= 0 && s.battlefield[static_cast<std::size_t>(pc.bf)].controller_index == side) { out.push_back(pc); }
        else if (pc.bf < 0 && pc.player == side) { out.push_back(pc); }
    }
    return out;
}
// Apply the keyed choice on `s` (candidates re-found at application; one that left is skipped).
void ProlifApply(GameState& s, int side, int controller, const std::vector<int>& keys)
{
    const std::vector<ProliferateCand> cands = ProlifSide(s, side);
    std::vector<int> chosen;
    const std::vector<int> all = [&] { std::vector<int> v; for (std::size_t i = 0; i < cands.size(); ++i) { v.push_back(static_cast<int>(i)); } return v; }();
    const std::vector<int> ks = ProlifKeys(s, cands, all);
    for (int k : keys)
    {
        const auto it = std::find(ks.begin(), ks.end(), k);
        if (it != ks.end()) { chosen.push_back(static_cast<int>(it - ks.begin())); }
    }
    if (!chosen.empty()) { ApplyProliferate(s, controller, cands, chosen); }
}

void BastionOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, const std::vector<int>& gone,
                    std::vector<Option>& out)
{
    if (c.window != Window::EndStep) { return; }
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    std::vector<std::string> done;
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0 || p.tapped) { continue; }
        if (std::find(unusable.begin(), unusable.end(), p.card.m_number) != unusable.end()) { continue; }
        if (std::find(gone.begin(), gone.end(), p.card.m_number) != gone.end()) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr || !d->params.tap_proliferate_cost.has_value() || RespActBlocked(c, p)) { continue; }
        if (std::find(done.begin(), done.end(), p.card.m_name.str()) != done.end()) { continue; }   // two Bastions: one
        const ManaCost cost = *d->params.tap_proliferate_cost;
        std::vector<int> un = unusable;
        un.push_back(p.card.m_number);   // {T} is part of the cost: it cannot pay its own {4}
        if (!CanPayLive(own, un, cost)) { continue; }
        done.push_back(p.card.m_name.str());
        // THE CHOICE (CR 701.34a: any number of permanents and/or players with a counter): our side in our state, theirs
        // in theirs -- the shared menus, each side's own identity fold and dominance collapse (ProliferateMenu); the
        // product is every combination. Both empty = nothing proliferated: dominated by pass (not offered).
        const std::vector<ProliferateCand> oc = ProlifSide(own, 0);
        const std::vector<ProliferateCand> xc = ProlifSide(X, 0);
        std::vector<std::vector<int>> om = oc.empty() ? std::vector<std::vector<int>>{ {} } : ProliferateMenu(own, 0, oc);
        std::vector<std::vector<int>> xm = xc.empty() ? std::vector<std::vector<int>>{ {} } : ProliferateMenu(X, 1, xc);
        if (std::find(om.begin(), om.end(), std::vector<int>{}) == om.end()) { om.push_back({}); }
        if (std::find(xm.begin(), xm.end(), std::vector<int>{}) == xm.end()) { xm.push_back({}); }
        const int src = p.card.m_number;
        for (const std::vector<int>& oi : om)
        {
            for (const std::vector<int>& xi : xm)
            {
                if (oi.empty() && xi.empty()) { continue; }
                const std::vector<int> okeys = ProlifKeys(own, oc, oi);
                const std::vector<int> xkeys = ProlifKeys(X, xc, xi);
                std::string lbl;
                for (int i : oi) { lbl += (lbl.empty() ? "" : ", ") + ProliferateCandLabel(own, oc[static_cast<std::size_t>(i)], 0); }
                for (int i : xi) { lbl += (lbl.empty() ? "" : ", ") + ProliferateCandLabel(X, xc[static_cast<std::size_t>(i)], 1); }
                Option o;
                o.label = p.card.m_name.str() + ": proliferate (" + lbl + ")";
                o.answerable = true;   // an activated ability: on the stack
                const PayBody body = [src, cost, un](GameState& g)
                {
                    const int si = BfIndex(g, src);
                    if (si < 0 || g.battlefield[static_cast<std::size_t>(si)].tapped) { return false; }
                    g.battlefield[static_cast<std::size_t>(si)].tapped = true;
                    return PayMana(g, un, cost);
                };
                GameState after;
                if (!Simulate(own, body, after)) { continue; }
                o.pay = Committed(body);
                o.pay_active = TapProjections(TapsOf(own, after));
                if (!okeys.empty()) { o.resolve_own = [okeys](GameState& g) { ProlifApply(g, 0, 0, okeys); }; }
                if (!xkeys.empty()) { o.resolve = [xkeys](GameState& g) { ProlifApply(g, 0, 1, xkeys); }; }
                out.push_back(std::move(o));
            }
        }
    }
}

// ---- (7) END-STEP FLASHBACK OF AN OWN-STATE INSTANT (Mystical Teachings; R7's) ----------------------------------------
void FlashbackOwnOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    if (c.window != Window::EndStep) { return; }
    const GameState& own = *c.owner;
    const GameState view = XCasterView(own, nullptr);
    std::vector<std::string> names;
    for (const Card& gc : own.players[0].graveyard)
    {
        const CardDefinition* d = Def(gc);
        if (d == nullptr || !d->params.flashback_cost.has_value() || EotKindOf(d) == EotKind::None) { continue; }
        if (std::find(names.begin(), names.end(), gc.m_name.str()) != names.end()) { continue; }
        names.push_back(gc.m_name.str());
        const int gn = gc.m_number;
        const ManaCost cost = GraveyardCastSpellCost(*d, view);   // the flashback cost, reducers applied (CR 601.2f)
        const CardDefinition* dd = d;
        const PayBody body = [gn, cost, unusable, dd](GameState& g)
        {
            Player& me = g.players[0];
            auto it = std::find_if(me.graveyard.begin(), me.graveyard.end(), [gn](const Card& x) { return x.m_number == gn; });
            if (it == me.graveyard.end() || !PayMana(g, unusable, cost)) { return false; }
            it = std::find_if(me.graveyard.begin(), me.graveyard.end(), [gn](const Card& x) { return x.m_number == gn; });
            if (it == me.graveyard.end()) { return false; }
            const Card card = *it;
            me.graveyard.erase(it);
            {
                const duelhook::OffTurnOwnCastScope offturn;
                FireOnCastTriggers(g, *dd, cost.ManaValue());
                ResolveOwnStack(g);
            }
            g.exile.push_back(card);   // CR 702.34a: exiled whenever it leaves the stack -- countered or resolved
            return true;
        };
        GameState after;
        if (!Simulate(own, body, after)) { continue; }
        Option o;
        o.label = gc.m_name.str() + " (flashback)";
        o.spell_def = d;
        o.spell_number = gn;
        o.pay = Committed(body);
        o.pay_active = TapProjections(TapsOf(own, after));
        const bool human = c.human;
        o.resolve_own = [gn, human](GameState& g)
        {
            // Back from the exile park onto the graveyard, where CastOwnInstant finds it; the flashback flag on its
            // entry files it in exile again (EffectHandler::MoveToGraveyard).
            auto it = std::find_if(g.exile.rbegin(), g.exile.rend(), [gn](const Card& x) { return x.m_number == gn; });
            if (it == g.exile.rend()) { return; }
            g.players[0].graveyard.push_back(*it);
            g.exile.erase(std::next(it).base());
            CastOwnInstant(g, gn, human, /*untap_pin=*/0, /*flashback=*/true);
        };
        out.push_back(std::move(o));
    }
}

// ---- (8) UNTAP-ON-RESOLVE VARIANTS (Frantic Search; P22's duel closure) -------------------------------------------------
// `o` is OwnActionOptions (b)'s option for `hn` (its pay simulated into `after`). One variant per distinct untap set of
// the resolver's own axis (ResolveUntapLandsOnResolve: pin 0 = the yield order, pins 1.. the per-class alternatives over
// the lands REALLY tapped -- identical sets folded by name). Each variant's resolve_own resolves with its pin; its resolve
// untaps the same lands' projections in X's state (the lands the dry run untapped). The pin is fixed when the option is
// chosen rather than as the spell resolves -- the same choice while nothing taps or untaps our lands between the cast and
// its resolution (stated).
void EotUntapVariants(const GameState& own, const GameState& after, const Option& o, int hn, bool human,
                      const CardDefinition& d, std::vector<Option>& out)
{
    const int n = d.params.untap_lands_on_resolve;
    const std::vector<std::vector<int>> classes = UntapLandClasses(after, 0, /*tapped_only=*/true);
    std::vector<int> sizes;
    int tapped = 0;
    for (const std::vector<int>& cl : classes) { sizes.push_back(static_cast<int>(cl.size())); tapped += static_cast<int>(cl.size()); }
    const int alts = (tapped <= n || classes.size() <= 1) ? 0
                   : std::min(kUntapPinCap, std::max(0, UntapSetCount(sizes, n, kUntapPinCap + 1) - 1));
    std::vector<std::string> seen;
    for (int pin = 0; pin <= alts; ++pin)
    {
        GameState r = after;
        {
            const RevealLogPause pause;
            CastOwnInstant(r, hn, false, pin);
        }
        std::vector<int> untapped;
        std::vector<std::string> nm;
        for (const Permanent& p : after.battlefield)
        {
            if (p.controller_index != 0 || !p.card.IsLand() || !p.tapped) { continue; }
            const int i = BfIndex(r, p.card.m_number);
            if (i >= 0 && !r.battlefield[static_cast<std::size_t>(i)].tapped)
            { untapped.push_back(p.card.m_number); nm.push_back(p.card.m_name.str()); }
        }
        std::sort(nm.begin(), nm.end());
        std::string key;
        for (const std::string& s : nm) { key += s + ","; }
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) { continue; }   // identical by name: one choice
        seen.push_back(key);
        Option v = o;
        if (alts > 0) { v.label = o.label + " (untap " + (key.empty() ? std::string("nothing") : key) + ")"; }
        v.resolve_own = [hn, human, pin](GameState& g) { CastOwnInstant(g, hn, human, pin); };
        v.resolve = [untapped](GameState& g)
        {
            for (int num : untapped)
            {
                const int i = BfIndex(g, kProjBase + num);
                if (i >= 0 && g.battlefield[static_cast<std::size_t>(i)].controller_index == 1)
                { g.battlefield[static_cast<std::size_t>(i)].tapped = false; }
            }
        };
        out.push_back(std::move(v));
    }
}

// AfterCast: an untap-on-resolve own instant (Frantic Search) while we hold a counter -- "Frantic, then counter with
// the lands it untapped" (the Rewind chain). A WINDOW bit and an offer: the draw-only use still waits for the end step.
bool EotUntapAfterCast(const GameState& own, const CardDefinition* d)
{
    if (d == nullptr || d->params.untap_lands_on_resolve <= 0 || EotKindOf(d) == EotKind::None) { return false; }
    for (const Card& h : own.players[0].hand) { if (HandCounterKind(Def(h)) != CtrKind::None) { return true; } }
    return false;
}

// ---- THE FAMILY DISPATCH ----------------------------------------------------------------------------------------------
void XSpellOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, const std::vector<int>& gone,
                   std::vector<Option>& out)
{
    XDrawOptions(c, unusable, out);
    XBurnOptions(c, unusable, out);
    XSweepOptions(c, unusable, out);
    XPutTutorOptions(c, unusable, out);
    TokenInstantOptions(c, unusable, out);
    BastionOptions(c, unusable, gone, out);
    FlashbackOwnOptions(c, unusable, out);
}

// The windows the families may need during the other side's coming turn (cheap over-approximations; each family
// re-checks).
unsigned XSpellWindows(const GameState& own)
{
    const unsigned aa = WindowBit(Window::AfterAttackers), ab = WindowBit(Window::AfterBlockers),
                   es = WindowBit(Window::EndStep), ac = WindowBit(Window::AfterCast);
    unsigned m = 0;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (d == nullptr) { continue; }
        const XDrawKind dk = XDrawKindOf(d);
        if (dk != XDrawKind::None)
        {
            m |= es;
            if (dk == XDrawKind::ModalDrawMill || d->params.draw_target_player || d->params.targeting == Targeting::Player)
            { m |= aa | ab; }   // the deck-out draw is lethal at any window
        }
        if (IsXBurn(d) || (IsXInstant(d) && d->params.x_damage_all_creatures)) { m |= aa | ab | es; }
        if (IsInstantPutTutor(d)) { m |= aa | es; }
        if (IsInstantTokenMaker(d)) { m |= aa | es; }
        if (EotUntapAfterCast(own, d)) { m |= ac; }
    }
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0 || p.tapped) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d != nullptr && d->params.tap_proliferate_cost.has_value()) { m |= es; }
    }
    for (const Card& gc : own.players[0].graveyard)
    {
        const CardDefinition* d = Def(gc);
        if (d != nullptr && d->params.flashback_cost.has_value() && EotKindOf(d) != EotKind::None) { m |= es; }
    }
    return m;
}

// ---- (9) RE-PRIORITY (E52): the own-action families at a deeper node where we hold priority with nothing above the
// window's object. Built on the node's TRACKED state (`c.owner`: every earlier act's costs and resolutions applied), so
// legality is re-checked after the exchange's earlier acts (R5's stated reason for the gap). Prowess on the projection
// at the cast, as Menu() does for the root menu.
void OwnActionsAtRepriority(const duelresp::ExchangeCtx& c, std::vector<Option>& out)
{
    if (c.holder_is_active || c.owner == nullptr || c.active == nullptr || c.level <= 0) { return; }
    for (const duelresp::ExchangeCtx::Item& it : c.stack) { if (it.ordinal != 0 && !it.gone) { return; } }
    duelresp::MenuCtx mc;
    mc.window = c.window;
    mc.active = c.active;
    mc.owner = c.owner;
    mc.site = c.site;
    mc.human = c.human;
    const std::vector<int> unusable = Unusable(*c.active, *c.owner);
    const std::vector<int> gone = Gone(*c.active, *c.owner);
    const std::size_t begin = out.size();
    const bool saved = t_xw_repriority;
    t_xw_repriority = true;
    OwnActionOptions(mc, unusable, gone, out);
    XSpellOptions(mc, unusable, gone, out);
    t_xw_repriority = saved;
    for (std::size_t i = begin; i < out.size(); ++i)
    {
        Option& o = out[i];
        const CardDefinition* d = o.spell_def;
        if (d == nullptr || d->card.IsCreature()) { continue; }
        const auto pay_active = o.pay_active;
        o.pay_active = [pay_active, d](GameState& active)
        {
            if (pay_active) { pay_active(active); }
            FireProwessFor(active, 1, *d);
        };
    }
}
