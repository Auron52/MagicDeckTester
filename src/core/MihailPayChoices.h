#pragma once
#include "Card.h"   // ManaCost (the playout pay-draw reserve)
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Trigger order is significant: payment can change mana before the next copy resolves.
// An unpinned choice is distinct from an explicitly pinned decline-all sequence.
struct MihailPayChoices
{
    bool pinned = false;
    // THE BEYOND-HORIZON PAY-DRAW POLICY (Leaf-Crowned Visionary's cast_subtype_pay_draw_cost; USER 2026-11-27:
    // "Leaf crowned-visionary should probably not decline the draw automatically even beyond the search horizon",
    // "If you don't have anything else to use the mana for it should draw."). Set ONLY on a plan the greedy
    // Solve() returned (a GreedyPermit site: the horizon playout / the depth-0 runner), never inside the search
    // window, where the trigger stays a searched pin (unpinned = decline, the pinned variants = pay). With it set,
    // an UNPINNED pay-draw trigger pays when the mana is spare (PayDrawPlayoutSpare, SpellEffects.h): the rest of
    // the applying line (g_line_unpaid_cost) plus the reserve (the plan's non-cast spends: activations) and,
    // before combat, the combat pump count stay payable. Mihail's token payment never reads it.
    // PACKED into the padding before `bits` (sizeof(Plan) / sizeof(GameState) are static-asserted and copied on
    // every node): one flag byte and a saturating per-field reserve (generic, {G}, {C} a byte each; W/U and B/R a
    // nibble each -- saturation can only under-reserve a colour past 15 pips of plan activations).
    std::uint8_t spare_flags = 0;   // bit 0: pay_spare; bit 1: pre-combat; bits 2-5: the SOFT hold's smallest item
    std::uint8_t res_generic = 0, res_green = 0, res_colorless = 0, res_wu = 0, res_br = 0;
    // THE SOFT HOLD (Shades extort excess-only rule, 2026-12-17 fix 3): generic mana held for CARDS the turn might
    // still cast (a tutor's find, a continuation's hand cards), as opposed to the firm reserve above (the line's own
    // spends). A card only needs its mana if the mana can buy it: PayDrawPlayoutSpare adds the soft hold only when
    // its SMALLEST item is affordable before the payment (else no held card is castable at all, so the {W/B} is
    // excess). res_hold = the items' sum (saturating), spare_flags bits 2-5 = the smallest item (saturating at 15).
    // In the padding byte before `bits` (no size change).
    std::uint8_t res_hold = 0;

    bool PaySpare() const { return (spare_flags & 1u) != 0; }
    bool SparePreCombat() const { return (spare_flags & 2u) != 0; }
    int SoftHoldSum() const { return res_hold; }
    int SoftHoldMin() const { return (spare_flags >> 2) & 15u; }
    // spare_flags bit 6, on a PINNED choice: the pay-draw source cast by this plan goes ahead of the casts it is to draw off
    // (USER 2027-01-01, Leaf-Crowned Visionary: "If the triggers are paid we need to put the 1-drops after"). The pin's
    // ordinals count that order; the provider's ArrangeCastOrder realises it (DecisionProvider::PayDrawSourceGoesAheadOf).
    bool SourceFirst() const { return (spare_flags & 64u) != 0; }
    void SetSourceFirst() { spare_flags = static_cast<std::uint8_t>(spare_flags | 64u); }
    void SetPaySpare(bool pre_combat, const ManaCost& r, int hold_sum = 0, int hold_min = 0)
    {
        auto b8 = [](int v) { return static_cast<std::uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v)); };
        auto n4 = [](int v) { return static_cast<std::uint8_t>(v < 0 ? 0 : (v > 15 ? 15 : v)); };
        if (hold_sum <= 0) { hold_sum = 0; hold_min = 0; }
        else if (hold_min <= 0) { hold_min = 1; }
        spare_flags   = static_cast<std::uint8_t>(1u | (pre_combat ? 2u : 0u) | (static_cast<unsigned>(n4(hold_min)) << 2));
        res_hold      = b8(hold_sum);
        res_generic   = b8(r.generic);
        res_green     = b8(r.green);
        res_colorless = b8(r.colorless);
        res_wu        = static_cast<std::uint8_t>(n4(r.white) | (n4(r.blue) << 4));
        res_br        = static_cast<std::uint8_t>(n4(r.black) | (n4(r.red) << 4));
    }
    ManaCost SpareReserve() const
    {
        ManaCost r;
        r.generic = res_generic; r.green = res_green; r.colorless = res_colorless;
        r.white = res_wu & 15; r.blue = res_wu >> 4; r.black = res_br & 15; r.red = res_br >> 4;
        return r;
    }
    std::uint64_t SpareWord() const
    {
        return static_cast<std::uint64_t>(spare_flags) | (static_cast<std::uint64_t>(res_generic) << 8)
             | (static_cast<std::uint64_t>(res_green) << 16) | (static_cast<std::uint64_t>(res_colorless) << 24)
             | (static_cast<std::uint64_t>(res_wu) << 32) | (static_cast<std::uint64_t>(res_br) << 40)
             | (static_cast<std::uint64_t>(res_hold) << 48);
    }
    std::vector<std::uint8_t> bits;

    bool IsPinned() const { return pinned; }
    bool Paid(std::size_t ordinal) const
    { return pinned && ordinal < bits.size() && bits[ordinal] != 0; }
    // WELL OF LOST DREAMS (lifegain_may_pay_draw) rides the same pin with its own reading: slot k is the X BUDGET
    // injected at the k-th Well life-gain event of the apply (0..255; an unspent budget carries forward in
    // GameState::lifegain_draw_carry). The ordinal cursor is scripted_mihail_trigger_ordinal, shared because no
    // list runs a Well beside a Mihail-type or Visionary source (the fans stand down when they meet; disclosed).
    std::uint8_t Amount(std::size_t ordinal) const
    { return (pinned && ordinal < bits.size()) ? bits[ordinal] : static_cast<std::uint8_t>(0); }
    void Clear()
    {
        pinned = false; bits.clear();
        spare_flags = 0; res_generic = res_green = res_colorless = res_wu = res_br = res_hold = 0;
    }
    void Pin(std::size_t count) { pinned = true; bits.assign(count, 0); }

    // Binary successor, least significant choice first. Returns false after the last choice.
    bool Next()
    {
        for (std::uint8_t& bit : bits)
        {
            bit ^= 1;
            if (bit) { return true; }
        }
        return false;
    }

    template <typename Fold> void FoldValues(Fold&& fold) const
    {
        fold(pinned ? 1ull : 0ull);
        if (PaySpare() || SourceFirst()) { fold(0x5A4ED0A000000000ull ^ SpareWord()); }   // a playout plan / a source-first pin
        if (!pinned) { return; }
        fold(static_cast<std::uint64_t>(bits.size()));
        for (std::uint8_t bit : bits) { fold(static_cast<std::uint64_t>(bit)); }
    }
    std::string Label() const
    {
        std::string result;
        result.reserve(bits.size() + 1);
        if (SourceFirst()) { result.push_back('^'); }
        for (std::uint8_t bit : bits)
        {
            if (bit <= 9) { result.push_back(static_cast<char>('0' + bit)); }   // a Well X budget may exceed 1
            else { result += "(" + std::to_string(static_cast<int>(bit)) + ")"; }
        }
        return result;
    }
    bool operator==(const MihailPayChoices& other) const
    {
        if (SpareWord() != other.SpareWord()) { return false; }
        return pinned == other.pinned && (!pinned || bits == other.bits);
    }
    bool operator!=(const MihailPayChoices& other) const { return !(*this == other); }
};
