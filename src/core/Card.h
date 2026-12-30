#pragma once
#include <type_traits>
#include <string>
#include <vector>
#include <optional>
#include <cstdint>
#include <functional>
#include "SubtypeRegistry.h"
#include "NameRegistry.h"

struct CardDefinition; // fwd decl: Card caches a pointer into the CardDatabase (see m_def)

// Kindred (CR 308; formerly "Tribal"): a card type that only ever appears beside another card type
// (Eldrazi Conscription is a Kindred Enchantment). It is deliberately NOT in IsPermanent's list --
// Kindred alone is not a permanent type; the card is a permanent through its other type.
enum class CardType { Land, Creature, Instant, Sorcery, Enchantment, Artifact, Planeswalker, Battle, Kindred };
enum class Color { White, Blue, Black, Red, Green, Colorless };

// Human-readable colour name, for play-event text and viewer labels only (never parsed back).
inline const char* ColorName(Color c)
{
    switch (c)
    {
        case Color::White:     return "White";
        case Color::Blue:      return "Blue";
        case Color::Black:     return "Black";
        case Color::Red:       return "Red";
        case Color::Green:     return "Green";
        case Color::Colorless: return "Colorless";
    }
    return "?";
}
enum class Keyword
{
    Haste, Flying, Trample, Deathtouch, Lifelink, FirstStrike, DoubleStrike,
    Vigilance, Reach, Defender, Indestructible, Flash, Menace, Prowess, Exalted,
    // Suspend (Lotus Bloom): an INERT keyword-ability tag -- the mechanic is modelled structurally via
    // CardParams::suspend_time_counters (Action::Kind::Suspend + CastOffSuspend), not by this enum. Kept
    // only so the Scryfall keywords field ["Suspend"] stays faithful; no engine code reads it.
    Suspend,
    // Splice (Desperate Ritual): an INERT keyword-ability tag -- the "Splice onto Arcane {1}{R}" mechanic
    // is modelled structurally via CardParams::splice_onto_arcane (Action::splice_count scaling cost+float),
    // not by this enum. Kept only so the Scryfall keywords field ["Splice"] stays faithful; no code reads it.
    Splice,
    // Storm (Dragonstorm): an INERT keyword-ability tag -- the storm mechanic is modelled structurally via
    // CardParams::tutor_to_battlefield + GameState::spells_cast_this_turn (put storm+1 Dragons), not by this
    // enum. Kept only so the Scryfall keywords field ["Storm"] stays faithful; no engine code reads it.
    Storm,
    // Enchant (every Aura): an INERT keyword-ability tag -- the aura's attach mechanic is modelled
    // structurally via CardParams::is_aura + Permanent::aura_attached_to, not by this enum. Kept only so the
    // Scryfall keywords field ["Enchant"] stays faithful; no engine code reads it.
    // Hexproof (Slippery Bogle, Gladecover Scout, Alpha Authority's grant): an INERT keyword-ability
    // tag -- "can't be the target of spells/abilities your opponents control." Provably inert vs the
    // passive goldfish opponent (no opponent spells/abilities target our creatures). No engine code
    // reads it; kept so the Scryfall keywords field ["Hexproof"] stays faithful.
    Hexproof,
    Enchant,
    // Equip (Lightning Greaves): an INERT keyword-ability tag -- the equip mechanic is modelled
    // structurally via CardParams::is_equipment + Permanent::equipped_to + Action::Kind::Equip,
    // not by this enum. Kept only so the Scryfall keywords field ["Equip"] stays faithful.
    Equip,
    // Umbra armor (Hyena/Spider/Lion Umbra): an INERT keyword-ability tag -- "if enchanted creature would be
    // destroyed, instead destroy this Aura." Provably inert vs the passive goldfish opponent (no removal /
    // combat damage ever destroys our creatures). Kept only so the Scryfall keywords field stays faithful.
    UmbraArmor,
    // Rampage (Varchild's War-Riders): an INERT keyword-ability tag -- "+1/+1 per blocker beyond the
    // first." Provably inert vs the passive goldfish opponent (it never blocks). Kept only so the
    // Scryfall keywords field stays faithful; no engine code reads it.
    Rampage,
    // Cumulative upkeep (Varchild's War-Riders): an INERT keyword-ability tag -- the mechanic is
    // modelled structurally via CardParams::cumulative_upkeep_opp_token + Permanent::age_counters
    // (always-paid opponent-token gifts), not by this enum. Kept only so the Scryfall keywords field
    // ["Cumulative upkeep"] stays faithful; no engine code reads it.
    CumulativeUpkeep,
    // Strive (Twinflame): an INERT keyword-ability tag -- the "costs {2}{R} more per extra target"
    // mechanic is modelled structurally via CardParams::strive_cost (searched extra-target-count
    // plan variants), not by this enum. Kept only so the Scryfall keywords field stays faithful.
    Strive,
    // Treasure (Gold Rush): an INERT keyword-ability tag (Scryfall marks Treasure-token makers with
    // it) -- the mechanic is modelled structurally via CardParams::creates_treasures + the
    // "Treasure Token" card def's sac-for-mana. Kept only so the Scryfall keywords field stays
    // faithful; no engine code reads it.
    Treasure,
    // Metalcraft (Puresteel Paladin): an INERT ability-word tag -- the mechanic is modelled
    // structurally via CardParams::metalcraft_equip_zero_artifacts (EquipCostGenericNow). Kept
    // only so the Scryfall keywords field stays faithful; no engine code reads it.
    Metalcraft,
    // Regenerate (Deathbellow Raider's "{2}{B}: Regenerate this creature"): an INERT keyword-ability
    // tag. Regeneration is a replacement effect for DESTRUCTION, and nothing the OPPONENT does
    // destroys our creatures (it never blocks, casts, or removes -- see Combat.cpp, which has no
    // blocker path at all). Kept only so the Scryfall keywords field ["Regenerate"] stays faithful;
    // no engine code reads it. Disclosed deferral D8. (Prevent Damage, 2026-09-27: our OWN
    // Pyrohemia / Rolling Earthquake / Shriekmaw CAN destroy Dimir House Guard, so its regeneration
    // is not inert there -- a PROVISIONAL deferral recorded on that card and in its ledger.)
    Regenerate,
    // Bestow (Gnarled Scarhide): an INERT keyword-ability TAG -- the mechanic itself is fully modelled
    // structurally via CardParams::bestow_cost + Action::bestow + the DB's synthesized
    // "<name> (Bestowed)" aura face. Kept only so the Scryfall keywords field ["Bestow"] stays
    // faithful; no engine code reads this enumerator.
    Bestow,
    // Cycling: parseable but DELIBERATELY UNUSED. The mechanic is modelled structurally via
    // CardParams::cycling_cost, and this repo's convention is that cards.json does NOT tag it in
    // `keywords` -- every cycling card (Lonely Sandbar, Forgotten Cave, the Triomes, Cloud of
    // Faeries) leaves it off, and audit_card_fields.py strips it from the Scryfall side
    // (MODELED_ELSEWHERE_KEYWORDS) so tagging it is a HARD MISMATCH. The enumerator exists only so
    // a pasted-verbatim Scryfall keywords array does not throw.
    Cycling,
    // Devoid (Eldrazi Displacer): an INERT keyword ABILITY tag -- "this card has no color."
    // Provably inert here: nothing in the engine reads a CARD's colour (colour lives on mana, and
    // the one colour-of-a-permanent reader, Natural Order's "sacrifice a green creature", keys on
    // a created_token_color param rather than the card). Kept so the Scryfall keywords field
    // ["Devoid"] stays faithful; no engine code reads it.
    Devoid,
    // Investigate (Conservatory / Kitchen): an INERT keyword-ACTION tag (Scryfall marks Clue-token
    // makers with it) -- the mechanic is modelled structurally via CardParams::tap_investigate_cost
    // (or nth_spell_investigate / etb_investigate)
    // + the "Clue Token" card def's sac_draw_cost. Kept only so the Scryfall keywords field stays
    // faithful; no engine code reads it.
    Investigate,
    // Persist (Kitchen Finks, Murderous Redcap): an INERT keyword-ability tag -- the mechanic is
    // modelled structurally via CardParams::persist (OnCreatureDies returns the card with a -1/-1
    // counter through MinusCounterReplacement). Kept only so the Scryfall keywords field stays
    // faithful; no engine code reads this enumerator.
    Persist,
    // Evoke (Reveillark): an INERT keyword-ability tag -- the mechanic is modelled structurally via
    // CardParams::evoke_cost + Action::evoke (alternate-cost cast variant that self-sacrifices on
    // entry). Kept only so the Scryfall keywords field stays faithful; no engine code reads it.
    Evoke,
    // Convoke (Chord of Calling): an INERT keyword-ability tag -- the mechanic is modelled
    // structurally via CardParams::convoke (cast-time cost reduction from tapping creatures, see
    // ConvokeBodies). Kept only so the Scryfall keywords field stays faithful; no engine code reads
    // this enumerator.
    Convoke,
    // Ward (Kitesail Larcenist's "ward {1}"): an INERT
    // keyword-ability tag -- "whenever this becomes the target of a spell or ability an opponent
    // controls, counter it unless that player pays {cost}." Provably inert vs the passive goldfish
    // opponent, which never casts spells or activates abilities, so nothing ever targets our
    // permanents. Kept only so the Scryfall keywords field ["Ward"] stays faithful; no engine code
    // reads it.
    Ward,
    // Fear (Dimir House Guard, Shriekmaw): an INERT evasion tag -- "can't be blocked except by
    // artifact creatures and/or black creatures." Provably inert vs the passive goldfish opponent,
    // which never blocks. Kept only so the Scryfall keywords field stays faithful.
    Fear,
    // Transmute (Dimir House Guard): an INERT keyword-ability tag -- the mechanic is modelled
    // structurally via CardParams::transmute_cost (a from-hand Channel-kind action + ApplyTransmute).
    Transmute,
    // Eternalize (Timeless Witness): an INERT keyword-ability tag -- the mechanic is modelled
    // structurally via CardParams::eternalize_cost (Action::Kind::Eternalize + ApplyEternalize).
    Eternalize,
    // Jump (Cid, Freeflier Pilot): an INERT keyword-ability tag, carried only so the keywords array
    // stays faithful to Scryfall. It is a CONDITIONAL evasion grant ("during your turn, Cid has
    // flying"), and Keyword::Flying is deliberately NOT granted instead: the engine has no layer
    // for a turn-conditional keyword, so an unconditional grant would be unfaithful, while the
    // conditional one buys nothing -- nothing blocks anywhere in this engine, so evasion cannot
    // change an outcome. NOTE KeywordFromString THROWS on an unmapped keyword, so a cards.json
    // entry listing "Jump" without this enumerator crashes card loading rather than degrading.
    Jump,
    // Aura swap (Arcanum Wings): an INERT keyword-ability tag -- the "{cost}: exchange this Aura with an
    // Aura card in your hand" mechanic is modelled structurally via CardParams::aura_swap_cost
    // (Action::Kind::AuraSwap + the in-combat swap pin), not by this enum. Kept so the Scryfall keywords
    // field ["Aura Swap"] stays faithful.
    AuraSwap,
    // Landfall (Rampaging Baloths, Avenger of Zendikar, Omnath, Phylath, Courser of Kruphix, Khalni
    // Heart Expedition, Searing Blaze): an INERT ability-word tag (CR 207.2c -- an ability word has no
    // rules meaning of its own). The triggers are modelled structurally by the CardParams landfall_*
    // params and the OnLandEntered chokepoint (SpellEffects.h); no engine code reads this enumerator.
    // It exists so Scryfall's keywords array can be pasted VERBATIM (KeywordFromString throws on an
    // unmapped keyword -- see Jump's note).
    Landfall,
    // Reconfigure (Lizard Blades): the mechanic is modelled by CardParams::reconfigure_cost. Unlike
    // the inert tags above, this one IS read: it is the cheap no-lookup test for "an Equipment that
    // stops being a creature while attached" in the creature-ness refresh's hot loop.
    Reconfigure,
    // Madness (Markov Baron, Asylum Visitor): an INERT keyword-ability tag. The mechanic is modelled
    // structurally -- CardParams::madness_cost (a card's OWN madness) and
    // grants_madness_creature_subtype (Falkenrath Gorger's static grant), read at every discard by
    // MadnessCostsFor (SpellEffects.h, the madness core). No engine code reads this enumerator; it
    // exists so Scryfall's keywords array can be pasted VERBATIM (KeywordFromString throws on an
    // unmapped keyword -- see Jump's note).
    Madness,
    // Landwalk / Swampwalk (Street Wraith): INERT evasion tags, the Fear precedent. Scryfall lists BOTH
    // ("Landwalk" is the umbrella keyword, "Swampwalk" the instance), so both exist to let the keywords
    // array be pasted verbatim (KeywordFromString throws on an unmapped keyword -- see Jump's note).
    // Provably inert vs the passive goldfish opponent: landwalk only restricts BLOCKS (CR 702.14), and
    // nothing blocks anywhere in this engine. No engine code reads either enumerator.
    Landwalk,
    Swampwalk,
    // Morbid (Reaper from the Abyss): an INERT ability-word tag (CR 207.2c), the Landfall precedent. The
    // trigger is modelled by CardParams::endstep_morbid_destroy_target_creature + GameState::
    // creature_died_this_turn; no engine code reads this enumerator. It exists so Scryfall's keywords array
    // can be pasted VERBATIM (KeywordFromString throws on an unmapped keyword -- see Jump's note).
    Morbid,
    // Kaheera's eligible sideboard copy has a searched {3} companion action;
    // main-deck copies remain ordinary cards. Other companion conditions are not modeled.
    Companion,
    Islandwalk,  // inert evasion tag; appended to preserve existing keyword-mask ordinals
    // Unearth (Hellspark Elemental): an INERT keyword-ability tag -- the mechanic is modelled
    // structurally via CardParams::unearth_cost (Action::Kind::Unearth + ApplyUnearth, the
    // Permanent::unearthed exile replacement). No engine code reads this enumerator; it exists so
    // Scryfall's keywords array can be pasted VERBATIM (KeywordFromString throws on an unmapped
    // keyword -- see Jump's note).
    Unearth,
    // Champion (Nova Chaser): an INERT keyword-ability tag -- the mechanic is modelled structurally via
    // CardParams::champion_subtype (ResolveChampionEtb / ReturnChampionedCard). No engine code reads this
    // enumerator; it exists so Scryfall's keywords array can be pasted VERBATIM (see Jump's note).
    Champion,
    // Multikicker (Joraga Warcaller) / Squad (Galadhrim Brigade): INERT keyword-ability tags -- the mechanics are
    // modelled structurally via CardParams::multikicker_cost / squad_cost (the "(Kicked xK)" faces + Action::
    // kick_count). No engine code reads these enumerators; they exist so Scryfall's keywords array can be pasted
    // VERBATIM (see Jump's note).
    Multikicker,
    Squad,
    // Surge (Fall of the Titans): an INERT keyword-ability tag -- the alternative cost is modelled structurally via
    // CardParams::surge_cost (EffectiveSpellCostImpl's alternate base, CastXPips, Action::surge_pending). No engine
    // code reads this enumerator; it exists so Scryfall's keywords array can be pasted VERBATIM (see Jump's note).
    Surge,
    // Shroud (Wall of Denial, 2026-12-01): ENFORCED, not an inert tag -- CreatureHasShroud reads the printed
    // keyword, so Assault Formation's {G} grant ("target creature with defender") cannot target the Wall.
    Shroud,
    // Shadow (Soltari Visionary): an INERT evasion tag, the Fear / Landwalk precedent. Shadow restricts only
    // BLOCKING (CR 702.28b: it can block or be blocked by only creatures with shadow); nothing blocks anywhere
    // in this engine and the passive opponent never attacks, so it cannot change an outcome. No engine code reads
    // this enumerator; it exists so Scryfall's keywords array can be pasted VERBATIM (see Jump's note).
    Shadow,
    // Undying (Geralf's Messenger): an INERT keyword-ability tag, the Persist idiom -- the mechanic is
    // modelled structurally via CardParams::undying (OnCreatureDies returns the card with a +1/+1
    // counter). Appended to preserve existing keyword-mask ordinals; no engine code reads it.
    Undying,
    // Cipher (CR 702.99): an INERT keyword-ability tag -- the mechanic is param-modelled (CardParams::cipher).
    Cipher,
    // PROTECTION FROM A COLOUR (CR 702.16; Wild Pair 2026-12-25 -- Hunted Horror's gift "3/3 green Centaur creature
    // tokens with protection from black"). ENFORCED for TARGETING through PermanentProtectedFromSource
    // (SpellEffects.h: a source of a protected colour cannot target the permanent). Its blocking / damage /
    // enchant halves have no reader because the goldfish opponent never blocks or deals damage. Parsed from
    // "Protection from <colour>" in a token's keywords (BuildTokenProto) and in a card's printed keywords
    // (KeywordFromString). ProtectionColorMask (SpellEffects.h) maps the five bits to a Color mask. Appended so
    // every existing ordinal keeps its bit; no card or token carried one before, so every existing mask is unchanged.
    ProtectionFromWhite,
    ProtectionFromBlue,
    ProtectionFromBlack,
    ProtectionFromRed,
    ProtectionFromGreen,
    // ENGINE MARKER, NOT A PRINTED KEYWORD (Rhonas the Indomitable, 2026-12-25): this card carries a "can't attack
    // unless ..." restriction (CardParams::attack_requires_other_power). Stamped on the DEFINITION card at load
    // (CardDatabase::LoadFromJson) and therefore copied onto every battlefield copy exactly like Defender, so
    // CanAttackFull -- the hot attack-legality predicate, which has no GameState -- tests one bit and only a marked
    // card pays the definition lookup (the Defender / DefenderMayAttack shape). A function of the card NAME, so no key
    // needs it folded. KeywordFromString never returns it (cards.json cannot set it).
    AttackRestricted,
    // Sentinel: MUST stay last. Keyword ordinals are bit indices into Card::m_keyword_mask (uint64_t).
    KeywordCount_
};
// The keyword mask is a uint64_t bitset indexed by enumerator ordinal. Before 2026-09-26 it was a
// uint32_t with Bit() = `1u << k`, so Persist(32) / Evoke(33) / Convoke(34) were undefined behaviour
// and on x86 (shift count masked to 5 bits) silently aliased Haste / Flying / Trample -- giving
// Kitchen Finks and Murderous Redcap phantom HASTE. This assert stops the next overflow at compile time.
static_assert(static_cast<int>(Keyword::KeywordCount_) <= 64,
              "Keyword enum outgrew Card::m_keyword_mask (uint64_t) -- widen the mask");
enum class Supertype { Legendary, Basic, Snow, World };

struct ManaCost
{
    int generic   = 0;
    int white     = 0;
    int blue      = 0;
    int black     = 0;
    int red       = 0;
    int green     = 0;
    int colorless = 0;  // {C} symbols
    bool has_x    = false;
    uint8_t twobrid_count = 0;   // TWOBRID pip count -- see twobrid_color below (padding slot)
    int  x_pips   = 0;  // number of {X} symbols (Crackle with Power = {X}{X}{X} -> 3). The chosen
                        // X is paid x_pips times as generic; max affordable X divides by x_pips.

    // Two-colour hybrid pips ({B/G}: pay with EITHER colour; Deathrite Shaman, user-directed
    // 2026-08-06). REPRESENTATION: the pip's FIRST listed colour is baked into the flat colour
    // ints above exactly as the historical collapse did (so every flat reader -- ManaValue,
    // colour-demand heuristics, equality, signatures -- is BYTE-IDENTICAL to the pre-hybrid
    // engine; the smoke suite proved churn otherwise on Slippery Bogle). The metadata below only
    // ADDS payable assignments: ExpandHybrids(bits) moves a first-colour pip over to the second
    // colour per set bit, and the affordability/payment sites (ManaPool::CanPay, TapForCostShared,
    // PayFromPool) try assignments in bits order -- bits==0 IS the old flat cost, so behaviour
    // changes only where the old collapse could not pay at all. Each entry packs the two colours
    // as (first << 4) | second in printed order; Figure of Destiny needs six pips.
    // A number/colour pip ({2/B}) is NOT a hybrid -- see twobrid_count below.
    uint8_t hybrid_count   = 0;
    uint8_t hybrid_pair[6] = {0, 0, 0, 0, 0, 0};

    // PHYREXIAN pips ({G/P}: pay {G} OR 2 life -- CR 107.4f; Birthing Pod, user-directed
    // 2026-09-05 after the green-only collapse cost the T3 cast+activate line). REPRESENTATION
    // mirrors hybrid: the pip's COLOUR is baked into the flat ints above (so ManaValue, colour
    // demand, equality and every flat reader are byte-identical to the old collapse), and the
    // metadata below only ADDS payable assignments. It is deliberately NOT in hybrid_pair: the
    // life side is not a colour, and no payment site may treat it as one. The choice mana-vs-life
    // is a SEARCH branch, not a payment preference (paying life frees a source for the rest of
    // the turn), so the expansion happens at ACTION ENUMERATION (CollectActions' phyrexian
    // post-pass emits one variant per life-paid pip count, cost pre-stripped via
    // StripPhyrexianForLife + Action::phyrexian_life carrying the life charge) -- the shared
    // payment machinery never sees a phyrexian pip. 2 slots: no card carries more than 2.
    uint8_t phyrexian_count    = 0;
    uint8_t phyrexian_color[2] = {0, 0};   // Color of each pip's mana side, printed order

    // TWOBRID pips ({2/B}: pay ANY TWO mana, or one {B} -- CR 107.4e; Beseech the Queen, the
    // Prevent Damage deck, 2026-09-27). REPRESENTATION is the phyrexian one turned round: the
    // pip's ALL-GENERIC side ({2}) is baked into `generic`, so ManaValue() is the printed MV
    // (Beseech = 6, CR 202.3f) for every flat reader, and the all-generic payment is always legal.
    // The metadata below only ADDS the cheaper coloured assignments, and -- like phyrexian, unlike
    // hybrid -- the choice is a SEARCH branch at ACTION ENUMERATION, not a payment preference
    // (paying {B} spends one black source where {2} spends two of anything, and which is right
    // depends on the rest of the turn). CollectActions' twobrid post-pass emits one variant per
    // coloured-pip count k (PayTwobridWithColor(k), Action::twobrid_colored = k); the payment
    // machinery never sees a twobrid pip. Before this existed the parser read {2/B} as {B} (MV 3).
    // 3 slots: no card carries more than 3.
    // LAYOUT: twobrid_count sits in the padding after has_x (below) and twobrid_color in the tail
    // padding here, so it did not increase sizeof(ManaCost) when first introduced. Figure of
    // Destiny later expanded the hybrid pair array to six, increasing the size by eight bytes.
    uint8_t twobrid_color[3] = {0, 0, 0};  // Color of each pip's coloured side, printed order

    // SNOW pips ({S}: pay with one mana from a snow SOURCE, any type -- CR 106.4b; Arcum's
    // Astrolabe / Frost Augur / Scrying Sheets / Rimefeather Owl, user-directed 2026-09-06
    // "handled in a forward-looking manner that will handle cases with mixed manabases").
    // REPRESENTATION mirrors hybrid/phyrexian: each {S} pip is baked into `generic` (so
    // ManaValue, colour demand, equality and every flat reader are byte-identical to the old
    // {S}-as-generic collapse), and this count only CONSTRAINS payment: the payer settles
    // snow_pips of the generic pips from actual snow sources (ManaPayment's snow-restricted
    // generic loop), and the enumerator pool's CanPayFlat requires snow_pips <= snow_units.
    // On an all-snow manabase every check degenerates to the flat one (byte-identical); on a
    // mixed base a non-snow source can no longer pay an {S} pip. Floating/ritual mana is
    // conservatively treated as NON-snow (it cannot pay {S}; disclosed, no current deck mixes
    // rituals with snow costs).
    uint8_t snow_pips = 0;

    // X counts as 0 outside the stack (CR 202.3). Hybrid pips are already counted in their
    // first colour's flat int.
    int ManaValue() const { return generic + white + blue + black + red + green + colorless; }
    // Memberwise equality (C++20 defaulted: every member, so a new field is compared automatically).
    // Used by TurnSolver::Plan / Action equality (the combat-pin main-phase share).
    bool operator==(const ManaCost&) const = default;

    // True when this cost is nothing but generic and plain coloured pips -- no hybrid, phyrexian,
    // twobrid or snow metadata and no {X}. Those four are fixed-capacity side tables whose pips are
    // ALSO baked into `generic`/the flat colour ints by the parser, so a cost carrying one cannot be
    // combined field-wise with another (see PlusAdditionalCost).
    bool IsFlat() const
    {
        return hybrid_count == 0 && phyrexian_count == 0 && twobrid_count == 0
            && snow_pips == 0 && !has_x && x_pips == 0;
    }

    // CR 601.2b -- an ADDITIONAL cost (kicker, CR 702.33) is ADDED INTO the total cost, whereas an
    // ALTERNATIVE cost (evoke CR 702.75, bestow CR 702.103) REPLACES it. So this returns
    // base + extra, and that is the whole and only difference between the kicker path and the
    // evoke_cost / bestow_cost paths, which assign their cost straight over the printed one.
    // Saproling Migration: {1}{G} + kicker {4} = {5}{G}.
    //
    // ONLY `extra` MUST BE FLAT; `this` MAY CARRY ANYTHING. The base cost is copied whole, so every
    // exotic-pip slot it owns survives untouched with its indices still matching the flat ints they
    // were baked into -- it is the ADDED cost whose metadata has nowhere to go. No printed kicker
    // carries such a pip (they are generic or plain coloured), so rather than silently drop
    // metadata and produce a cost that pays wrong, the caller asserts extra.IsFlat() first. If a
    // card ever needs a hybrid kicker, that assert is the place it will say so.
    ManaCost PlusAdditionalCost(const ManaCost& extra) const
    {
        ManaCost c   = *this;
        c.generic   += extra.generic;
        c.white     += extra.white;
        c.blue      += extra.blue;
        c.black     += extra.black;
        c.red       += extra.red;
        c.green     += extra.green;
        c.colorless += extra.colorless;
        return c;
    }

    // Flat copy with hybrid pip i moved from its FIRST colour to its SECOND when bit i of `bits`
    // is set (bits == 0 returns the plain flat cost). Result carries no hybrid metadata.
    ManaCost ExpandHybrids(unsigned bits) const
    {
        ManaCost c = *this;
        c.hybrid_count = 0;
        for (int i = 0; i < 6; ++i) { c.hybrid_pair[i] = 0; }
        auto bump = [&c](int col, int delta)
        {
            switch (static_cast<Color>(col))
            {
                case Color::White:     c.white     += delta; break;
                case Color::Blue:      c.blue      += delta; break;
                case Color::Black:     c.black     += delta; break;
                case Color::Red:       c.red       += delta; break;
                case Color::Green:     c.green     += delta; break;
                case Color::Colorless: c.colorless += delta; break;
            }
        };
        for (int i = 0; i < hybrid_count; ++i)
        {
            if ((bits >> i) & 1u)
            {
                bump(hybrid_pair[i] >> 4, -1);
                bump(hybrid_pair[i] & 0xF, +1);
            }
        }
        return c;
    }

    // Pay `pips` of the phyrexian pips with 2 life each (CR 107.4f): each paid pip's colour
    // comes OFF the flat count it was baked into, and its metadata slot retires (highest slot
    // first -- deterministic; with at most 2 identical-colour slots per card the order is
    // unobservable). The LIFE half is the caller's: enumeration stamps Action::phyrexian_life
    // = 2*pips and the apply/executor deduct it after the mana payment succeeds.
    void StripPhyrexianForLife(int pips)
    {
        for (int k = 0; k < pips && phyrexian_count > 0; ++k)
        {
            const uint8_t col = phyrexian_color[--phyrexian_count];
            phyrexian_color[phyrexian_count] = 0;
            switch (static_cast<Color>(col))
            {
                case Color::White:     if (white     > 0) { --white;     } break;
                case Color::Blue:      if (blue      > 0) { --blue;      } break;
                case Color::Black:     if (black     > 0) { --black;     } break;
                case Color::Red:       if (red       > 0) { --red;       } break;
                case Color::Green:     if (green     > 0) { --green;     } break;
                case Color::Colorless: if (colorless > 0) { --colorless; } break;
            }
        }
    }

    // Pay `pips` of the twobrid pips with their COLOURED side (one coloured mana instead of {2}):
    // each converted pip takes 2 off `generic` and adds one to its colour, and its metadata slot
    // retires (highest slot first -- the same deterministic order as StripPhyrexianForLife).
    // Enumeration stamps Action::twobrid_colored = pips; every site that re-prices a committed
    // cast from the printed cost re-applies it (the phyrexian recompute sites, lockstep).
    void PayTwobridWithColor(int pips)
    {
        for (int k = 0; k < pips && twobrid_count > 0; ++k)
        {
            const uint8_t col = twobrid_color[--twobrid_count];
            twobrid_color[twobrid_count] = 0;
            generic = generic >= 2 ? generic - 2 : 0;
            switch (static_cast<Color>(col))
            {
                case Color::White:     ++white;     break;
                case Color::Blue:      ++blue;      break;
                case Color::Black:     ++black;     break;
                case Color::Red:       ++red;       break;
                case Color::Green:     ++green;     break;
                case Color::Colorless: ++colorless; break;
            }
        }
    }

    // Canonical MTG notation: {X}{N}{W}{U}{B}{R}{G}{C}
    std::string ToString() const
    {
        // NOTE: hybrid pips render as their FIRST colour's plain pip (they are baked into the
        // flat ints below). Deliberate: the regression play digest folds this string
        // (GameLogger::LogCastSpell manaPaid), so rendering {G/U} would phantom-churn every
        // existing digest (proved on the auras deck). Payment semantics are unaffected; the
        // authoritative printed cost lives in cards.json's mana_cost/oracle_text.
        std::string s;
        if (has_x)    { s += "{X}"; }
        if (generic > 0) { s += "{" + std::to_string(generic) + "}"; }
        for (int i = 0; i < white;     ++i) { s += "{W}"; }
        for (int i = 0; i < blue;      ++i) { s += "{U}"; }
        for (int i = 0; i < black;     ++i) { s += "{B}"; }
        for (int i = 0; i < red;       ++i) { s += "{R}"; }
        for (int i = 0; i < green;     ++i) { s += "{G}"; }
        for (int i = 0; i < colorless; ++i) { s += "{C}"; }
        return s;
    }

    // DISPLAY-ONLY rendering that keeps hybrid pips intact ({R/W}{G} rather than ToString()'s
    // {R}{G}). Strictly separate from ToString() because that one is folded into the regression
    // PLAY DIGEST (GameLogger::LogCastSpell manaPaid), so it must keep rendering the baked first
    // colour forever -- see its note. This one has no such consumer: it exists for the human-facing
    // decision JSON, where showing Trace of Abundance as {R}{G} tells the player the deck's white
    // sources cannot cast it, which is false and is exactly the kind of thing a play viewer must
    // not get wrong. Identical to ToString() for every cost with no hybrid pip.
    std::string ToDisplayString() const
    {
        // x_pips > 1 ({X}{X} Walking Ballista, {X}{X}{X} Crackle with Power) takes the long path too:
        // ToString() prints a single {X} (digest-folded, so it stays), which told the player the
        // Ballista costs X rather than 2X (LifegainHeliodCombo claude-play sweep).
        if (hybrid_count == 0 && twobrid_count == 0 && x_pips <= 1) { return ToString(); }
        int rem[6] = { white, blue, black, red, green, colorless };
        static const char* kSym[6] = { "W", "U", "B", "R", "G", "C" };
        auto sym = [&](int col) -> const char*
        { return (col >= 0 && col < 6) ? kSym[col] : "?"; };
        std::string s;
        if (has_x)       { for (int i = 0; i < std::max(1, x_pips); ++i) { s += "{X}"; } }
        // TWOBRID pips ({2/B}) are baked into `generic` as {2} each (see twobrid_color); un-bake
        // them for display, or Beseech the Queen reads "{6}" (claude-play sweep gi7).
        const int gen = generic - 2 * static_cast<int>(twobrid_count);
        if (gen > 0) { s += "{" + std::to_string(gen) + "}"; }
        for (int i = 0; i < static_cast<int>(twobrid_count) && i < 3; ++i)
        { s += "{2/"; s += sym(static_cast<int>(twobrid_color[i])); s += "}"; }
        // Hybrids first (printed order), each un-baked from the first colour's flat count.
        for (int i = 0; i < hybrid_count; ++i)
        {
            const int c1 = hybrid_pair[i] >> 4, c2 = hybrid_pair[i] & 0xF;
            if (c1 >= 0 && c1 < 6 && rem[c1] > 0) { --rem[c1]; }
            s += "{"; s += sym(c1); s += "/"; s += sym(c2); s += "}";
        }
        for (int c = 0; c < 6; ++c)
        { for (int i = 0; i < rem[c]; ++i) { s += "{"; s += sym(c); s += "}"; } }
        return s;
    }
};

struct Card
{
    // NB: this struct is deep-copied once per search node (~0.55 copies/node), so
    // every member here is paid for on the hot path. Fields that are never read
    // during simulation are deliberately kept OUT of it -- e.g. a card's oracle
    // text and Scryfall id live only on the CardDefinition in CardDatabase, since
    // dispatch is by template/params, not by parsing rules text at runtime.
    //
    // The small-enum sets (types / supertypes / colors / keywords) are stored as
    // bitmasks rather than std::vector. Types/supertypes/colors have < 32 values and
    // fit a uint32_t; Keyword has > 32 and uses a uint64_t. Copying is a register move (no per-copy
    // heap allocation) and Has*() is an O(1) bit test instead of a linear scan.
    // This is the dominant clone cost on the hot path -- every card formerly paid
    // a heap alloc/free for its (always non-empty) type set on each GameState copy.
    // Subtypes stay a vector<string>: they are string-matched (lord subtype checks)
    // and would need an intern table to pack, which the lord paths don't justify.
    //
    // MEMBER ORDER IS A CACHE-LAYOUT CONTRACT, not alphabetical or historical (2026-09-25).
    // Everything a BOARD WALK reads -- m_name / m_name_hash / m_def (LookupCached), m_number,
    // the four masks (Is*/Has*), and P/T -- is packed into the FIRST 64 BYTES, i.e. one cache
    // line; the members only a CAST or a DISPLAY path reads (m_mana_cost at 48 bytes, m_subtypes,
    // the staged-card fields) follow it. Before this, m_mana_cost sat at offset 32 and shoved
    // m_def out to 128, so the single statement `LookupCached(p.card)` inside a scan touched
    // line 0 (m_name) AND line 2 (m_def) for every permanent. Reordering also dropped
    // sizeof(Card) 136 -> 128, which matters twice over because Card is Permanent's first member
    // and is deep-copied per search node. Adding a member: put it after m_toughness only if a
    // per-permanent scan reads it, otherwise at the END, and keep the hot block <= 64 bytes.
    InternedName m_name;   // interned: an 8-byte pointer into a process-wide name registry (see
                           // NameRegistry.h). Reads convert implicitly to const std::string&; this
                           // keeps Card trivially copyable so vector<Card> copy/erase are memcpy/
                           // memmove. m_name_hash (below) is still the std::hash of the name string.
    // Cached std::hash of m_name. The search folds card NAMES into the transposition-table
    // key (BuildSimKey) once per card per node via std::hash<std::string>{}(m_name); caching
    // it here turns that hot per-node hash into a load. MUST be refreshed (RehashName) at the
    // few sites that assign m_name -- a stale value would change the TT key (a bug, caught by
    // the byte-identical smoke/regression gate). Copied with the card (stays consistent).
    uint64_t    m_name_hash = 0;

    // ---- HOT BLOCK (bytes 0-63): everything a per-permanent board scan touches. ----------------
    // Memoized pointer to this card's CardDatabase entry, resolved lazily by
    // CardDatabase::LookupCached(const Card&). The DB is a lifetime singleton whose
    // entries are never erased/relocated, so the pointer stays valid; it is copied
    // along with the card (a cheap register move) so a card resolved once carries its
    // definition through every GameState deep-copy in the search -- eliminating the
    // repeated name-hash + hashtable find that dominated the profile after the
    // by-value-Lookup fix. nullptr means "not yet resolved" (re-resolves on next use).
    //
    // DERIVED FROM m_name: it must be reset to nullptr anywhere m_name is reassigned
    // (token P/T naming), and it must NEVER feed BuildSimKey / game-log output / any
    // hashing -- a heap address is non-deterministic across runs and would break the
    // deterministic-budget contract. (BuildSimKey folds only chosen fields, not the
    // struct, so it is unaffected.)
    //
    // ACCESSED VIA std::atomic_ref, NOT AS A PLAIN POINTER -- see CardDatabase::LookupCached.
    // Some Card objects are process-wide SHARED: EvalCard passes the CardDatabase's own
    // `def.card` prototype straight into ComputeLordBonus, so every worker thread lazily fills
    // the SAME m_def. Every writer stores the identical value, so no result can change, but a
    // non-atomic write racing a read is still UB (ThreadSanitizer flags it). atomic_ref is used
    // rather than making the member std::atomic because std::atomic is not trivially copyable,
    // and Card's triviality is load-bearing: with m_name the last non-trivial member, vector<Card>
    // copy/erase lower to memcpy/memmove (see NameRegistry.h). Relaxed ordering is sufficient --
    // the pointee is immutable, published before any thread starts, and there is nothing to
    // order against. On x86-64 a relaxed atomic load/store is a plain mov, so this is free.
    mutable const CardDefinition* m_def = nullptr;

    int         m_number    = 0;    // per-copy stable ID (1–60); assigned at deck setup
    uint32_t    m_type_mask      = 0;    // set of CardType  (see Bit())
    uint32_t    m_supertype_mask = 0;    // set of Supertype
    uint32_t    m_color_mask     = 0;    // set of Color
    uint64_t    m_keyword_mask   = 0;    // set of Keyword (uint64_t: the enum has > 32 values -- see
                                         // the static_assert after enum Keyword). Offset 40, so the
                                         // hot block still ends at exactly byte 64.
    std::optional<int>     m_power;      // null for non-creatures
    std::optional<int>     m_toughness;
    // ---- end of the hot block (exactly 64 bytes) ------------------------------------------------

    // Read only when a card is CAST, enumerated or rendered -- never by a board scan, so it is
    // deliberately kept out of the cache line above even though it is 48 bytes of the object.
    ManaCost m_mana_cost;
    SubtypeSet  m_subtypes;              // creature/land subtypes (e.g. "Sliver", "Goblin", "Mountain"):
                                         // interned-id storage, iterates as std::string (see SubtypeSet)
    bool        m_is_staged = false; // true while the card is a staged (exiled) card in hand
    // Apex of Power impulse-exile marker: this staged card was exiled by Apex ("you may cast SPELLS
    // from among them"), so if it is a LAND it may NOT be PLAYED (a land is played, not cast; CR 601.2).
    // Set ONLY in Apex's exile loop (DrawTopAsImpulseStaged) -- never on Light Up / Expressive Iteration
    // / Soulfire staged cards, whose lands MUST stay playable. The land-play sites skip a staged card
    // with this bit; every other card leaves it false -> byte-identical. Travels with the card (copied).
    bool        m_impulse_no_land = false;
    // Placed AFTER the two bools (2026-09-26): with m_keyword_mask widened to 64 bits the hot block is
    // a full 64 bytes, so the tail is mana(48) + subtypes(10) + 2 bools = 60, and this int fills bytes
    // 124-127 in the original 128-byte Card; six hybrid slots now make Card 136 bytes.
    int         m_staged_expiry = 0; // last turn this staged card may be played (CR 406); valid when m_is_staged
    // TYPE STATICS (Enchanted Evening / Opalescence, RefreshTypeStatics in SpellEffects.h; 2026-11-26): what the
    // last refresh ADDED to this battlefield copy, so the next one can undo exactly that and re-apply. Bits:
    // kTsAddedEnchantment (EE's layer-4 type), kTsAddedCreature (Opalescence's layer-4 type), kTsSetPt
    // (Opalescence's layer-7b base P/T = mana value; the overwritten base is in m_ts_saved_power / _tough, with
    // kTsHadPower / kTsHadTough recording whether that base was set at all -- std::optional's has_value).
    // ON THE CARD, NOT THE PERMANENT, ON PURPOSE: a permanent that leaves carries its card (the graveyard, exile,
    // an O-Ring / Parallax Wave link) and a copy effect copies it, so a dirty card re-entering is undone by its
    // own bits at the first refresh (CR 400.7: a new object; CR 706.2: the copiable values exclude layer-4 / 7b
    // effects). In Card's tail padding (bytes 132-134 of 136): sizeof(Card) and sizeof(Permanent) unchanged.
    // Zero for every card of every deck without a type static -> byte-identical there. Derived from the board
    // (which statics are out and which cards they apply to), so no key folds it. The saved base is an int8:
    // a printed P/T outside [-128, 127] does not exist.
    static constexpr uint8_t kTsAddedEnchantment = 1;
    static constexpr uint8_t kTsAddedCreature    = 2;
    static constexpr uint8_t kTsSetPt            = 4;
    static constexpr uint8_t kTsHadPower         = 8;
    static constexpr uint8_t kTsHadTough         = 16;
    uint8_t     m_ts_mask        = 0;
    int8_t      m_ts_saved_power = 0;
    int8_t      m_ts_saved_tough = 0;
    // Physical ownership survives stolen-card casting and copy/face changes. Zero retains
    // legacy zone ownership; the other values identify a real player/head, never a token.
    enum class OriginHead : uint8_t { Legacy = 0, Player0, Player1, Opponent2 };
    OriginHead  m_origin_head = OriginHead::Legacy;

    void PreservePhysicalIdentityFrom(const Card& original)
    { m_number = original.m_number; m_origin_head = original.m_origin_head; }
    // THE NUMBER BANDS (Legacy origin). Deck cards 1..N; tokens from kFirstTokenNumber (GameState::next_token_number);
    // then the CARD bands -- the opponent's deck (opponentdeck::kNumberBase 100000, its 2HG head 110000), the wish
    // pool (GoldFishRunner::DealWishPool, 200000+) and the selected companion (300000) -- and from
    // kFirstOppSpawnNumber the passive opponent's scheduled spawns, which ARE tokens (GameState's note). So a number
    // >= 1000 is a token only OUTSIDE [kFirstCardBandNumber, kFirstOppSpawnNumber): the old ">= 1000" test called a
    // WISHED sideboard card a token, so a Glittering-Wished Last Stand in the graveyard was no card to a
    // graveyard reader (Last Stand claude-play sweep, 2026-12-26). Same two-band test the exile-all sites open-code
    // (SpellEffects.h ResolveExileAllOfType / ResolveExileAllAndSetLife).
    static constexpr int kFirstTokenNumber     = 1000;
    static constexpr int kFirstCardBandNumber  = 100000;
    static constexpr int kFirstOppSpawnNumber  = 500000;
    static constexpr bool IsTokenNumber(int n)
    { return n >= kFirstTokenNumber && (n < kFirstCardBandNumber || n >= kFirstOppSpawnNumber); }
    bool IsTokenCard() const
    { return m_origin_head == OriginHead::Legacy && IsTokenNumber(m_number); }


    // The enum value's ordinal is its bit index. CardType/Supertype/Color have < 32 values; Keyword
    // has > 32, so its mask and Bit() are 64-bit (a 32-bit `1u << 32` is UB -- see enum Keyword).
    static constexpr uint32_t Bit(CardType t)  { return 1u << static_cast<int>(t); }
    static constexpr uint32_t Bit(Supertype s) { return 1u << static_cast<int>(s); }
    static constexpr uint32_t Bit(Color c)     { return 1u << static_cast<int>(c); }
    static constexpr uint64_t Bit(Keyword k)   { return uint64_t{1} << static_cast<int>(k); }

    // Recompute m_name_hash; call after any assignment to m_name. The hash must match
    // exactly what BuildSimKey/graveyard folding used before (std::hash<std::string>).
    void RehashName() { m_name_hash = std::hash<std::string>{}(m_name); }

    // IN-PLACE rename of an existing card object (a battlefield permanent becoming something else:
    // Oko's Elk, Kitesail Larcenist's Treasure). Assigning m_name alone is a trap: m_def memoizes
    // the CardDatabase entry of the OLD name, so LookupCached would keep returning the original
    // card's definition -- an Elked Birds of Paradise still tapping for mana. Rename keeps the
    // three name-derived fields together: the name, its cached hash, and the def memo (reset to
    // "unresolved", so the next LookupCached re-resolves the NEW name -- nullptr if it has no DB
    // entry, the ordinary state of a creature token). Fresh Card objects (a token being built)
    // need only m_name + RehashName, since their m_def is still nullptr.
    void Rename(const std::string& name)
    {
        m_name = name;
        RehashName();
        m_def = nullptr;
    }

    void AddType(CardType t)       { m_type_mask      |= Bit(t); }
    // Layer-4 type REMOVAL on a permanent's own Card copy (Heliod, Sun-Crowned: "isn't a creature"
    // below devotion five -- RefreshDevotionCreatures). Only ever applied to a battlefield
    // permanent's copy, never to a definition (CR 706.2 copiable values stay printed).
    void RemoveType(CardType t)    { m_type_mask      &= ~Bit(t); }
    void AddSupertype(Supertype s) { m_supertype_mask |= Bit(s); }
    void AddColor(Color c)         { m_color_mask     |= Bit(c); }
    void AddKeyword(Keyword k)     { m_keyword_mask   |= Bit(k); }
    // Counter-threshold keywords (Voice of the Blessed) are toggled on the PERMANENT's own Card
    // copy by RefreshCounterThresholdKeywords, the same layer-6 pattern RemoveType uses for
    // Heliod's devotion creature-ness -- so every HasKeyword reader is right at once.
    void RemoveKeyword(Keyword k)  { m_keyword_mask   &= ~Bit(k); }

    bool IsLand()     const { return HasType(CardType::Land); }
    bool IsCreature() const { return HasType(CardType::Creature); }
    bool IsInstant()  const { return HasType(CardType::Instant); }
    bool IsSorcery()  const { return HasType(CardType::Sorcery); }
    bool IsEnchantment() const { return HasType(CardType::Enchantment); }

    // "A PERMANENT CARD" (CR 110.4a / 109.2): a card with one of the six permanent types. Written
    // as the explicit disjunction rather than !(Instant || Sorcery) so a card with NO types set
    // reads false (the safe direction) instead of "permanent".
    //
    // CALLERS MUST PASS A DEFINITION CARD (CardDatabase::LookupCached(raw)->card). A card sitting
    // in a library or graveyard is a NAME-ONLY PLACEHOLDER with an EMPTY type mask, so this returns
    // false for every one of them (the ExileTop / ApplyRadMill trap) -- which for Genesis Wave
    // would mean putting nothing at all, and for an inverted test everything.
    bool IsPermanentCard() const
    {
        return IsCreature() || IsLand() || IsEnchantment()
            || HasType(CardType::Artifact) || HasType(CardType::Planeswalker)
            || HasType(CardType::Battle);
    }

    bool HasType(CardType t)       const { return (m_type_mask      & Bit(t)) != 0; }
    bool HasSupertype(Supertype s) const { return (m_supertype_mask & Bit(s)) != 0; }
    bool HasColor(Color c)         const { return (m_color_mask     & Bit(c)) != 0; }
    bool HasKeyword(Keyword k)     const { return (m_keyword_mask   & Bit(k)) != 0; }

    // Number of colors this card is (popcount of the color mask; 0 = colorless, CR 105.2).
    // Used by Mana Cannons (damage = colors of cast spell), Ancient Cornucopia (lifegain),
    // and Jared Carthalion's -3 (+1/+1 counters = target's color count).
    int ColorCount() const
    {
        uint32_t m = m_color_mask;
        int n = 0;
        while (m) { m &= m - 1; ++n; }
        return n;
    }
    bool IsMulticolored() const { return ColorCount() >= 2; }
    // Complete memberwise equality (the mana oracle shares identical boards; see BoardsEqual).
    bool operator==(const Card&) const = default;
};

// Card's triviality is a PERFORMANCE CONTRACT, not an accident: with InternedName (an 8-byte
// pointer) as the last non-trivial-looking member, vector<Card> copy/erase lower to
// memcpy/memmove, which is what makes the per-search-node GameState deep copy cheap (see
// NameRegistry.h). It is asserted here so a future member -- e.g. "just make m_def a
// std::atomic" -- fails the build instead of silently costing a per-card element-wise copy on
// every search node. Use std::atomic_ref for concurrent access to a member instead
// (CardDatabase::LookupCached does).
static_assert(std::is_trivially_copyable<Card>::value,
              "Card must stay trivially copyable -- vector<Card> copy/erase relies on memcpy");
