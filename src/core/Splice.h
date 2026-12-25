#pragma once
// P19 -- SPLICE ONTO ARCANE, the cross-card pack (CR 702.47).
//
// "As you cast an Arcane spell, you may reveal this card from your hand and pay its splice cost. If you do, add this
// card's effects to that spell." The pack is the SET of splice cards revealed onto ONE Arcane host cast, with a target
// (and, for Psychic Puppetry, a tap/untap mode) per spliced instance. It is a SEARCHED cast axis: CollectActions emits
// one cast variant per pack (TurnSolver.cpp, the "P19 SPLICE PACK" post-pass), the cast Action carries the encoded pack
// (Action::splice_pack), both cast paths read it off the cast riders (CastRiders::splice_pack), and the executor's
// StackEntry carries it to resolution (StackEntry::splice_pack). Executor and rollout resolve it with the SAME helper
// (SpellEffects.h ResolveSplicedParts) -- lockstep by construction.
//
// The legacy same-name Desperate Ritual splice (Action::splice_count, a ritual splicing k copies of ITSELF) is NOT a
// pack: it keeps its own route byte-for-byte (see IsPackSpliceSource in SpellEffects.h). A pack never holds a ritual.
//
// ENCODING. The pack rides as an InternedName (8 bytes on the fat Action, pointer equality, trivially copied) holding a
// canonical string "name|target|mode;name|target|mode;...". Canonical = parts sorted by (name, target, mode), so two
// packs that differ only in the order their identical-text parts were listed encode identically (the order of spliced
// effects is a sound fold for every splice card in the pool: see ResolveSplicedParts). Empty string = no pack, which is
// every cast of every existing deck (byte-identical: every reader tests empty() first).
//   name   : the splice card's name (cards.json). Never contains '|' or ';' (checked by DecodeSplicePack's caller).
//   target : the FixedBurnPin convention -- 0 the opponent, -1 the caster, > 0 a permanent's card number; 0 for an
//            untargeted part (Evermind).
//   mode   : Psychic Puppetry: 1 untap, 2 tap (a nil "do nothing" part is never emitted -- dominated by not splicing
//            it). 0 for every other card.
#include <algorithm>
#include <cstdlib>
#include <string>
#include <tuple>
#include <vector>

struct SplicePart
{
    std::string name;
    int         target = 0;
    int         mode   = 0;
    bool operator==(const SplicePart&) const = default;
    bool operator<(const SplicePart& o) const
    { return std::tie(name, target, mode) < std::tie(o.name, o.target, o.mode); }
};

struct SplicePack
{
    std::vector<SplicePart> parts;
    bool empty() const { return parts.empty(); }
    void Canonicalize() { std::sort(parts.begin(), parts.end()); }
    int CountOf(const std::string& name) const
    {
        int n = 0;
        for (const SplicePart& p : parts) { if (p.name == name) { ++n; } }
        return n;
    }
};

inline std::string EncodeSplicePack(SplicePack pack)
{
    pack.Canonicalize();
    std::string out;
    for (const SplicePart& p : pack.parts)
    {
        if (!out.empty()) { out += ';'; }
        out += p.name;
        out += '|';
        out += std::to_string(p.target);
        out += '|';
        out += std::to_string(p.mode);
    }
    return out;
}

// Malformed input decodes to the parts read so far (never throws): a pack is only ever produced by EncodeSplicePack.
inline SplicePack DecodeSplicePack(const std::string& s)
{
    SplicePack pack;
    std::size_t pos = 0;
    while (pos < s.size())
    {
        std::size_t end = s.find(';', pos);
        if (end == std::string::npos) { end = s.size(); }
        const std::string item = s.substr(pos, end - pos);
        const std::size_t b1 = item.find('|');
        const std::size_t b2 = b1 == std::string::npos ? std::string::npos : item.find('|', b1 + 1);
        if (b1 != std::string::npos && b2 != std::string::npos)
        {
            SplicePart p;
            p.name   = item.substr(0, b1);
            p.target = std::atoi(item.substr(b1 + 1, b2 - b1 - 1).c_str());
            p.mode   = std::atoi(item.substr(b2 + 1).c_str());
            pack.parts.push_back(std::move(p));
        }
        pos = end + 1;
    }
    return pack;
}
