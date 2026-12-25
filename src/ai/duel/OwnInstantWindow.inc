// ---- 6b. W3-EOT: OUR OWN INSTANT-SPEED CASTS ON THE OTHER SIDE'S TURN (draw-go) AND THE FLASH FAMILY --------------
// docs/design/duel-control-response-architecture.md sections 5 and 6. Included by OpponentResponses.cpp INSIDE its
// anonymous namespace (after HumanResolutionScope, before CastOwnInstantPay); every helper it uses is defined above the
// include point. Kept in its own file so the sibling W3 packages' edits to OpponentResponses.cpp merge trivially.
//
// THE WINDOW. An own-state instant (its effect lands in OUR state: draws, digs, tutors, a put-back or discard) is an
// option of OwnActionOptions (b) at the END STEP, beside pass (the driver always offers pass, and pass wins ties): the
// draw-go line. Held counter mana is not committed (USER 2026-12-22 Q15 follow-up): the end-step window's own state
// already has this turn's earlier responses paid, so if nothing was countered the mana is free and the cast is just one
// more option; nothing forces or penalises a hold. HOLD = pass, always offered. Hold-vs-deploy planning (H0-H6) is not
// this package.
//   * Why the end step only, for a pure card-selection spell: the same spell earlier in X's turn reaches the same cards
//     with less information and less mana held, and X's turn cannot gain from our having drawn earlier -- the
//     dominance section 6's existing windows already state (architecture section 5). It is sound only while the
//     spell's result cannot change X's turn, so a spell with an ACTIVE-state part (Cryptic's tap / bounce, Charm's
//     steal, a flash blocker) is offered in every window where that part matters -- those are the modal menus (P4) and
//     the flash family below, not this classifier.
//   * The option is a SPELL (spell_def / spell_number set), so the active side's counters answer it, and R0's
//     resolve_own semantics apply: `pay` holds the costs only, `resolve_own` the resolution, which the driver skips when
//     the cast is countered (a countered end-step draw draws nothing; the card stays in our graveyard).
//
// ONE CLASSIFIER (EotKindOf) says which of our instants the window casts and through which resolution route. It is an
// ALLOWLIST of resolution shapes, never "any instant": an unlisted instant may act on the other side (a target in X's
// state the own-state resolver cannot reach) or make a resolution choice no chooser exposes, and casting it here would
// be a silent wrong model or an in-window greedy pick. Rows:
//   * Draw   -- IsInstantDraw (Brainstorm, Brainsurge, any fixed instant draw_spell; the put-back is OwnerChoose);
//   * Tutor  -- IsInstantTutor (Long-Term Plans, Worldly Tutor; the card is OwnerChoose);
//   * Resolve -- EotOwnResolveCard: an own-state resolution whose choices are exposed below. Its rows are PER-CARD
//     HOOKS, added by the light-up commits that need another branch's params (the report's readiness table names
//     them: cast_dig_count (W1-3: Peer Through Depths, Silundi Vision), Flow of Knowledge's land-count draw (W1-3,
//     through the Draw row), Fact or Fiction's pile (P8), Dig Through Time (look 7, take 2; delve)).
// Every resolution route runs in OUR state through the real resolver (EffectHandler::Resolve), so executor and rollout
// lockstep is the goldfish resolver's own; nothing here re-implements a card.
//
// RESOLUTION CHOICES. A choice a resolution makes AFTER the window (which dug card, which put-back, which tutored
// card) is duelresp::OwnerChoose: searched by the driver at the REAL resolution (OwnerPick: every candidate played
// forward by our engine; memoised for the turn so every reconstruction agrees), asked of a human (duel_owner_choice),
// and the provider's default (candidate 0) in the menu's dry run and the window scorer's leaf (the playout policy
// beyond the horizon). EotResolveSearched exposes a LOOK-TAKE DIG's pick that way: the rank pin ScriptedEtbDig (the
// same axis the own-turn search uses for that dig, Plan::etbdig_choice) is swept on copies; candidate 0 = no pin (the
// provider's front). Identical results by name are one candidate (a sound identity fold). Only a resolution a hook
// says digs is swept (EotResolutionDigs), so every other resolution is byte-for-byte the old one. A resolution choice
// the own-turn search carries on the cast's pin (StackEntry::tutor_target: Fact or Fiction's pile) is the same
// OwnerChoose over the pins a hook names (EotEntryPins, EotResolveOwnInstant); no row on this base.
//
// THE FLASH FAMILY (section 6). A creature card we may cast at instant speed -- printed Flash, or Teferi, Mage of
// Zhalfir's grant (core/FlashGrant.h CreatureHasFlashNow) -- is OwnActionOptions (d): after attackers when X attacked (a
// flash blocker) and at the end step (it untaps with us). `pay` = cost + cast triggers, `resolve_own` = it enters with
// its enter cascade (an enter LOOK-TAKE DIG's pick is EotResolveSearched's), `resolve` = its projection (PutResolve).
// The section-6 windows for a creature whose ENTER acts on X's turn (draw step / beginning of combat) or fuels a
// follow-up (AfterCast) are NOT offered: they need a per-card window hook (not written; no card on this base): Teferi's
// early lock is the deferred lock package, and Snapcaster / Gearhulk follow-ups need R3 / R7 (the report's table).
//
// THE SPLIT ROUTE. Every closure here acts on the RESPONDER's own state (`pay`, `resolve_own`: queued as Y's owner ops
// and run on Y's thread, in Y's process under the split) or on the active state through the existing projection
// closures (TapProjections, PutResolve). No active-side library operation is made, so these options need no new wire
// message and cannot open a split gap: in-process and split run the same closures on the same states (as the WP-C2
// Brainstorm option does). A hook that WOULD act in X's library (an opponent draw, Charm's "target player draws" at X)
// must record NoteGap("window_xop_unsupported") until R4's window_x_op lands -- none on this base.

// The structural bound of a look-take dig's rank axis: a look never examines more cards than this, so the sweep below
// never stops early on it. A correctness ceiling (the clamp ends the sweep first), never a budget cut.
constexpr int kEotDigRankGuard = 64;

// Our own state's result of a resolution, as a key: hand (sorted), library (in order), graveyard and exile -- by card
// NUMBER (`by_name` false: identical only when the same physical cards moved) or by NAME (true: the class fold, two
// copies of one card taken = one result).
std::string EotOwnKey(const GameState& g, bool by_name)
{
    const Player& me = g.players[0];
    auto id = [by_name](const Card& c) { return by_name ? c.m_name.str() : std::to_string(c.m_number); };
    std::vector<std::string> hand;
    for (const Card& c : me.hand) { hand.push_back(id(c)); }
    std::sort(hand.begin(), hand.end());
    std::string k;
    for (const std::string& s : hand) { k += s; k += ','; }
    k += '|';
    for (std::size_t i = 0; i < me.library.size(); ++i) { k += id(me.library[i]); k += ','; }
    k += '|';
    for (const Card& c : me.graveyard) { k += id(c); k += ','; }
    k += '|';
    for (const Card& c : g.exile) { k += id(c); k += ','; }
    return k;
}

// PER-CARD HOOK: does this card's resolution in our state hold a LOOK-TAKE DIG whose pick is the ScriptedEtbDig rank
// axis (PerformLookTakeDig)? Rows:
//   * an enter dig (etb_dig_count: PerformEtbDig) -- a flash creature's enter cascade;
//   * a CAST dig (cast_dig_count, W1-3: Peer Through Depths "look at the top five ... you may reveal an instant or
//     sorcery card", Silundi Vision's six with the rest in a random order) -- PerformLookTakeDig with the same pin;
//   // W3-EOT light-up rows (each needs another branch's params) go here.
bool EotResolutionDigs(const CardDefinition& d)
{
    return d.params.etb_dig_count > 0
        || d.params.cast_dig_count > 0;   // W3-EOT light-up [W1-3]
}

// The card names a candidate result added to our hand (for a human prompt and the log).
std::string EotTakenNames(const GameState& before, const GameState& after)
{
    std::vector<int> had;
    for (const Card& c : before.players[0].hand) { had.push_back(c.m_number); }
    std::string s;
    for (const Card& c : after.players[0].hand)
    {
        if (std::find(had.begin(), had.end(), c.m_number) != had.end()) { continue; }
        s += (s.empty() ? "" : ", ") + c.m_name.str();
    }
    return s.empty() ? std::string("nothing") : s;
}

// One resolution under a dig rank pin (-1 = no pin: the provider's front). Once a choice has been offered (`chosen`),
// the human-play dig chooser is held off for the resolution: the OwnerChoose answer is the one prompt and binds (the
// HumanResolutionScope convention for a tutor).
void EotApplyDigPin(GameState& h, int pin, bool chosen, const std::function<void(GameState&)>& resolve)
{
    DigChooser* const saved = g_play_dig_chooser;
    if (chosen) { g_play_dig_chooser = nullptr; }
    if (pin >= 0)
    {
        const ScriptedEtbDig scripted(pin);
        resolve(h);
    }
    else { resolve(h); }
    g_play_dig_chooser = saved;
}

// RESOLVE in our state with the look-take dig's pick SEARCHED (see the section comment). `digs` = the hook's answer for
// the resolving card (EotResolutionDigs); false -> exactly resolve(g), as before. Without a chooser installed (the dry
// run, the scorer's leaf) the sweep is skipped: OwnerChoose would return candidate 0 anyway.
void EotResolveSearched(GameState& g, const std::string& what, bool digs, const std::function<void(GameState&)>& resolve)
{
    const bool chooser = duelresp::t_owner_chooser != nullptr && *duelresp::t_owner_chooser;
    if (!digs || !chooser) { resolve(g); return; }
    // The rank axis: pin k on a copy, every k until the pin clamps (PerformLookTakeDig clamps a pin past its ranked list
    // onto the last entry, so the same result BY NUMBER as k-1 ends the axis). Rank 0 is the provider's front = no pin.
    std::vector<int> pins{ -1 };
    std::vector<std::string> labels;
    {
        const RevealLogPause pause;   // probes: no real draw, reveal or play event
        GameState base = g;
        EotApplyDigPin(base, -1, false, resolve);
        labels.push_back(EotTakenNames(g, base));
        std::string last_num = EotOwnKey(base, false);
        std::vector<std::string> seen{ EotOwnKey(base, true) };
        for (int k = 1; k < kEotDigRankGuard; ++k)
        {
            GameState h = g;
            EotApplyDigPin(h, k, false, resolve);
            const std::string num = EotOwnKey(h, false);
            if (num == last_num) { break; }   // clamped: the axis ended
            last_num = num;
            const std::string nm = EotOwnKey(h, true);
            if (std::find(seen.begin(), seen.end(), nm) != seen.end()) { continue; }   // identical by name: one choice
            seen.push_back(nm);
            pins.push_back(k);
            labels.push_back(EotTakenNames(g, h));
        }
    }
    if (pins.size() <= 1) { resolve(g); return; }
    duelresp::OwnerChoice oc;
    oc.what = what + " (the card taken)";
    oc.n = static_cast<int>(pins.size());
    oc.apply = [pins, resolve](GameState& h, int i) { EotApplyDigPin(h, pins[static_cast<std::size_t>(i)], true, resolve); };
    oc.describe = [labels](int i) { return "take " + labels[static_cast<std::size_t>(i)]; };
    const int k = duelresp::OwnerChoose(g, oc);
    EotApplyDigPin(g, pins[static_cast<std::size_t>(k)], true, resolve);
}

// PER-CARD HOOK: a resolution choice carried on the resolving entry's pin (StackEntry::tutor_target), the same string
// the own-turn search fans for that card's cast: the candidate pins, candidate 0 first (the provider's default). Empty =
// the card has no such choice. Rows (the light-up commits append them):
//   * [P8] Fact or Fiction (opp_separates_piles): pile 0 / pile 1 (oppchoice::EncodePilePin; pile 0 = the pile the
//     evaluator values higher, the provider's default). The separation itself is the OPPONENT's, made by
//     oppchoice::OpponentChooses in OUR state (P8's W0 adversarial model, public information only) in both routes; the
//     real opponent is asked only once R8's oppchoice::t_real_pick is installed (a named deferral, not a split gap: the
//     prediction is computed in our process both ways). Our pick comes after the reveal, as in the real game;
//   // W3-EOT light-up rows go here.
std::vector<std::string> EotEntryPins(const CardDefinition& d)
{
    if (d.params.opp_separates_piles > 0) { return { oppchoice::EncodePilePin(0), oppchoice::EncodePilePin(1) }; }   // W3-EOT light-up [P8]
    return {};
}

// RESOLVE one of our instants (CastOwnInstant's generic route, after its tutor and put-back branches): an entry-pin
// choice (EotEntryPins) is OwnerChoose over the pins -- each candidate's description is what it puts into our hand,
// computed on a copy only when a chooser is installed; a chosen pin holds the human dig chooser off (one prompt binds);
// otherwise the look-take dig route (EotResolveSearched), which is the plain resolve for every card without a hook.
void EotResolveOwnInstant(GameState& g, const StackEntry& e, const CardDefinition& d)
{
    const CardDefinition* dp = &d;
    auto with_pin = [e, dp](GameState& h, const std::string& pin)
    {
        StackEntry x = e;
        if (!pin.empty()) { x.tutor_target = pin; }
        (void)EffectHandler::Resolve(h, x, *dp);
    };
    const std::vector<std::string> pins = EotEntryPins(d);
    if (pins.size() > 1)
    {
        const bool chooser = duelresp::t_owner_chooser != nullptr && *duelresp::t_owner_chooser;
        std::vector<std::string> labels(pins.size());
        if (chooser)
        {
            const RevealLogPause pause;
            for (std::size_t i = 0; i < pins.size(); ++i)
            {
                GameState h = g;
                with_pin(h, pins[i]);
                labels[i] = EotTakenNames(g, h);
            }
        }
        duelresp::OwnerChoice oc;
        oc.what = d.card.m_name.str() + " (resolution choice)";
        oc.n = static_cast<int>(pins.size());
        oc.apply = [pins, with_pin](GameState& h, int i)
        {
            DigChooser* const saved = g_play_dig_chooser;
            g_play_dig_chooser = nullptr;
            with_pin(h, pins[static_cast<std::size_t>(i)]);
            g_play_dig_chooser = saved;
        };
        oc.describe = [labels, pins](int i)
        {
            const std::size_t k = static_cast<std::size_t>(i);
            return labels[k].empty() ? pins[k] : "take " + labels[k];
        };
        const int k = duelresp::OwnerChoose(g, oc);
        oc.apply(g, k);
        return;
    }
    EotResolveSearched(g, d.card.m_name.str(), EotResolutionDigs(d), [with_pin](GameState& h) { with_pin(h, std::string()); });
}

// PER-CARD HOOK: an instant whose resolution lands in OUR state only and whose choices are exposed (EotResolveSearched,
// the put-back / tutor OwnerChoose of CastOwnInstant, or a pin the hook's row names), beyond the Draw / Tutor rows.
// Rows (the light-up commits append them):
//   * [W1-3] a cast look-take dig and nothing else that acts (Peer Through Depths, Silundi Vision): the dig is our
//     library and hand, its pick EotResolveSearched's. A target or another effect would need its own row;
//   * [P8] Fact or Fiction (opp_separates_piles): reveal five of OUR library, both piles land in our hand / graveyard;
//     the pile is EotEntryPins' choice. (Intuition / Gifts Ungiven, P8's package casts, are NOT rows: their package
//     space needs the own-turn search's priced wave fan, which an OwnerChoose at resolution does not have -- a
//     follow-up; they are not offered at the end step.)
//   // W3-EOT light-up rows go here.
bool EotOwnResolveCard(const CardDefinition& d)
{
    const CardParams& p = d.params;
    if (p.targeting != Targeting::None) { return false; }
    if (p.cast_dig_count > 0) { return true; }   // W3-EOT light-up [W1-3]
    if (p.opp_separates_piles > 0) { return true; }   // W3-EOT light-up [P8]
    return false;
}

// PER-CARD HOOK (the Draw route): an instant draw_spell whose COUNT is read on resolution (IsInstantDraw requires a
// fixed draw > 0). Rows:
//   * [W1-3] Flow of Knowledge: "draw a card for each Island you control, then discard two cards" -- the count is the
//     CASTER's Islands (SpellDrawCount's controller, W1-3), the discard pair is the put-back OwnerChoose (post_draw_discard
//     derives put_back_from_hand; ResolvePutBackFromHand discards them).
bool EotVariableDrawCard(const CardDefinition& d)
{
    const CardParams& p = d.params;
    if (!d.card.IsInstant() || d.card.IsCreature() || d.tmpl != CardTemplate::DrawSpell || d.card.m_mana_cost.has_x)
    { return false; }
    if (p.targeting != Targeting::None || p.counters_target_spell_to_hand || p.counters_target_spell_to_graveyard)
    { return false; }
    return !p.draw_per_controlled_land_subtype.empty();   // W3-EOT light-up [W1-3]
}

enum class EotKind : std::uint8_t { None, Draw, Tutor, Resolve };

// THE CLASSIFIER (architecture section 5's OwnInstantOptions, fed by our hand; graveyard sources are R7's): which route
// casts this card in our state at the end step, or None. Copies of a card are one option (OwnActionOptions' identity
// fold); the cost is the caster's effective cost (WP-C1).
EotKind EotKindOf(const CardDefinition* d)
{
    if (d == nullptr) { return EotKind::None; }
    if (IsInstantDraw(d) || EotVariableDrawCard(*d)) { return EotKind::Draw; }
    if (IsInstantTutor(d)) { return EotKind::Tutor; }
    // A printed {X} instant is W3-X's (XSpellWindow.inc: the X families, X searched); these rows resolve a fixed cast.
    if (d->card.IsInstant() && !d->card.IsCreature() && !d->card.m_mana_cost.has_x && EotOwnResolveCard(*d))
    { return EotKind::Resolve; }
    return EotKind::None;
}

// A creature card the flash family may cast now (printed Flash or Teferi's grant), whose enter cascade our own state can
// carry (PutUnsupported: an enter trigger that acts on the other side, a copy). Replaces the keyword-only
// IsFlashCreature at both of section 6's call sites; byte-identical without a grant.
bool EotFlashCastable(const GameState& own, const CardDefinition* d)
{ return d != nullptr && CreatureHasFlashNow(own, 0, *d) && !PutUnsupported(*d); }

// The windows the classifier's cards and the flash family need during the other side's coming turn (OwnActionWindows'
// part for them; read from our own state before that turn -- cheap over-approximations, each window re-checks).
unsigned EotWindows(const GameState& own)
{
    const unsigned aa = WindowBit(Window::AfterAttackers), es = WindowBit(Window::EndStep);
    unsigned m = 0;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (d == nullptr) { continue; }
        if (EotKindOf(d) != EotKind::None) { m |= es; }
        if (EotFlashCastable(own, d)) { m |= aa | es; }
    }
    return m;
}

// ---- light-up [W1-1]: TYPECYCLING at instant speed (Lorien Revealed's islandcycling; Vedalken AEthermage's and Step
// Through's wizardcycling). The cycling option itself is OwnActionOptions (a) (every card with a cycling cost, the
// caster's effective cycling cost); its EFFECT is the search, routed here from CycleResolveOwn. The FIND is searched:
// one OwnerChoose candidate per distinct find NAME, in the order the own-turn search's cycle seeds use (TurnSolver
// TypecyclingFindNames, replicated: a land subtype -> the land search's identity classes; any other subtype -> the
// provider-ranked tutor candidates), candidate 0 = the provider's front. No find (empty library of that type): the
// search fails to find (CR 701.19b) and the library is still shuffled (TypecyclingResolve).
std::vector<std::string> EotTypecycleFinds(const GameState& g, const CardDefinition& cyc)
{
    std::vector<std::string> out;
    if (cyc.params.cycling_search_is_land)
    {
        for (const std::vector<std::string>& pk : LandSearchPicksMemo(g, 0, TypecyclingLandSpec(cyc.params)))
        { if (!pk.empty() && std::find(out.begin(), out.end(), pk[0]) == out.end()) { out.push_back(pk[0]); } }
    }
    else
    {
        for (const std::string& nm : RankedTutorCandidates(ResolveProvider(g), g, 0, TypecyclingTutorParams(cyc.params)))
        { if (std::find(out.begin(), out.end(), nm) == out.end()) { out.push_back(nm); } }
    }
    if (out.empty()) { out.push_back(std::string()); }
    return out;
}

void EotTypecycleResolveOwn(GameState& g, const CardDefinition& cyc)
{
    const std::vector<std::string> finds = EotTypecycleFinds(g, cyc);
    int k = 0;
    if (finds.size() > 1)
    {
        duelresp::OwnerChoice oc;
        oc.what = cyc.card.m_name.str() + " (typecycling: the card found)";
        oc.n = static_cast<int>(finds.size());
        const CardDefinition* cp = &cyc;
        oc.apply = [finds, cp](GameState& h, int i) { TypecyclingResolve(h, 0, *cp, finds[static_cast<std::size_t>(i)]); };
        oc.describe = [finds](int i) { return "find " + finds[static_cast<std::size_t>(i)]; };
        k = duelresp::OwnerChoose(g, oc);
    }
    TypecyclingResolve(g, 0, cyc, finds[static_cast<std::size_t>(k)]);
}
