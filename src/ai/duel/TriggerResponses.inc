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
// On the base every list's TriggerWindowKinds is 0, so steps 2-4 never act: the S1 points stay closed exactly as before.
namespace opresp
{
unsigned TriggerWindowKinds(const GameState& own)
{
    (void)own;
    // Light-up hook: OR in duelhook::TrigKindBit(...) for each answering card held (hand, or a battlefield source with
    // its activation affordable): e.g. a Sublime Epiphany in hand with {4}{U}{U} available -> CastTrigger | InlineTrigger.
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
