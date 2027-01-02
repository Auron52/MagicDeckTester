// W3-TRIG: TRIGGER RESPONSE WINDOWS -- the card-driven menu hook at the S1 trigger points (OpponentResponses.h, the
// TriggerWindowKinds / TriggerMenu comment). Included at the end of OpponentResponses.cpp, outside its namespace.
//
// HOW A TRIGGER POINT OPENS (both routes):
//   1. Before the active side X's real turn the driver reads the responder Y's TriggerWindowKinds(Y's state) into
//      RespCtx::trig_mask (DuelRunner RunDuel; DuelSplit.inc LocalPeer, sent to X's process in the turn brief).
//   2. The engine's S1 sites (core/DuelResponseHooks.h PrioritySite::Kind::CastTrigger / InlineTrigger) call t_priority
//      with the trigger as `site.object`; `site.counterable` says the site can skip the trigger's resolution.
//   3. The window driver opens an exchange there iff trig_mask names the kind (W3-R3's GenericWindowY S1 branch, gated
//      on Responder::DuelExchangeKinds() | RespCtx::trig_mask), with this menu as the root menu (DuelExchangeMenu's
//      result + TriggerMenu(...)), pass first, searched like every window. Its continuation re-pushes a native cast
//      trigger unless it was countered (DuelRunner.cpp TrigContinuation), and a countered object 0 sets site.countered.
//   4. The split: until the split's window request carries S1 sites, a trigger point the mask names is a GAP
//      ("trigger_window", DuelSplit.inc EmuWindow / RemoteWindow), never a silent divergence.
// Before STAGE2-DELVER C3 every list's TriggerWindowKinds was 0; now it names the S1 kinds only for a responder holding a
// castable counter-ability card (below), and step 3's in-process gate reads trig_mask beside DuelExchangeKinds.
namespace opresp
{
// STAGE2-DELVER C3 (docs/design/duel-stage2-delver.md section 5): THE FIRST LIGHT-UP -- a modal card with a
// CounterAbility mode (Sublime Epiphany; the only one in cards.json) in the responder's hand with its cost payable on its
// state before the active side's turn (what it can spend then: nothing untaps before its own turn) opens both S1 trigger
// kinds. The root menu there is the responder's DuelExchangeMenu (GenericWindowY's S1 branch) -> opresp::ExchangeMenu,
// whose C2 branch offers Sublime's counter-ability plans at the trigger, and only where the site honours a counter
// (PrioritySite::counterable) -- every other menu family skips a triggered object (hand counters need a spell; the
// re-priority own actions need level > 0). THE COST: nothing opens for a list without such a card, so none of the
// current five (Enchanted Evening, Stompy Surprise, Merfolk, Unpredictable Cyclone, Midrange Burn) ever opens a
// trigger window (none holds Sublime Epiphany); Delver Counterspell, Counterspells and Hinata open them only on a turn
// whose start finds Sublime in hand with six mana available. The split (EmuWindow / RemoteWindow) does not carry an S1
// site yet: there a named GAP ("trigger_window"), as designed. LEVER MTG_DUEL_TRIG_COUNTER_ABILITY, DEFAULT ON (a
// completeness fix that opens windows only for a deck holding such a counter, and then offers only legal casts).
unsigned TriggerWindowKinds(const GameState& own)
{
    static const bool on = EnvOn("MTG_DUEL_TRIG_COUNTER_ABILITY", true);
    if (!on || !ExchModalCountersOn()) { return 0u; }
    const std::vector<int> none;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsModalCard(d) || ModalModeIndex(*d, ModalMode::CounterAbility) < 0) { continue; }
        if (CanPayLive(own, none, EffectiveSpellCostFor(*d, own, 0))) { return duelresp::kTrigKindsMask; }
    }
    return 0u;
}

void TriggerMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out)
{
    if (c.site == nullptr || c.site->object == nullptr) { return; }
    if (c.site->kind != duelhook::PrioritySite::Kind::CastTrigger
        && c.site->kind != duelhook::PrioritySite::Kind::InlineTrigger) { return; }
    (void)out;
    // Light-up hook (see OpponentResponses.h): the per-card builders append here, each reading only c.active (X's
    // state, public under nc: GenericWindowY hands an NcModelOf copy), c.owner (Y's own state), c.site (the trigger and
    // whether it is counterable) and c.human (a human responder's menu is never pruned).
}
}  // namespace opresp
