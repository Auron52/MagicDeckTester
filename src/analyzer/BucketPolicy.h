#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "EquivalenceDiscovery.h"

// ---- Per-deck BUCKET POLICY -------------------------------------------------------------------
//
// The human ruling about which cards equivalence discovery may and may not put in one bucket. It
// lives beside the deck as `<stem>.buckets.json` and NO TOOL EVER WRITES IT. That is the whole
// point: it is the one bucketing input that survives a regeneration, a threshold change, a card-data
// edit and a play change, so a decision made once stays made.
//
// WHY IT EXISTS, concretely. Discovery clusters cards by the mean |Δ win-turn| per probe. The win
// turn is an INTEGER and the horizon is 8 turns, so the entire scale is "how many of the N probes
// moved by a whole turn" -- the shipped 0.01 threshold is literally "at most 4 probes out of 400".
// Measured on KittyEquipment, Colossus Hammer (equip {8}, +10/+10, needs a Puresteel-metalcraft or
// Balan cheat to attach at all) and O-Naginata (equip {2}, +3/+0 trample, attaches only to power 3+)
// differ on FIVE probes out of 400 -- and not even consistently: three favour the Hammer, two favour
// the Naginata, so the signed effect is ~0.0025 while the unsigned distance is 0.0175. The metric is
// not reporting that these cards are alike. It is reporting that it cannot see them: at one-turn
// granularity a card that changes the clock only in the games where its enabler shows up is
// invisible. Deciding such a pair by moving a constant is choosing between a count of 5 and a count
// of 4, which is noise. It is a judgement, so it belongs in a file with a reason attached.
//
// (The deeper fix -- a continuous objective that can resolve sub-turn differences -- would change
// bucketing for every deck and is a separate project. This makes the judgement expressible today,
// and would still be wanted afterwards: no metric decides whether two cards are the SAME CARD for
// the purpose of a keep decision.)
//
// FORMAT (both lists optional; `why` is mandatory on every group -- a ruling with no reason is a
// landmine for whoever reads it in six months):
//
//   {
//     "keep_apart": [
//       { "cards": ["Colossus Hammer", "O-Naginata"],
//         "why":   "Opposite dependency structures ..." }
//     ],
//     "merge": [
//       { "cards": ["Flooded Strand", "Windswept Heath"],
//         "why":   "..." }
//     ]
//   }
//
// `keep_apart` is a constraint on the CLUSTERING (a veto on the union), because a split cannot be
// applied afterwards: single-linkage may have chained the pair through a third card, and there is no
// well-defined way to undo that. `merge` is applied after clustering, through the same path the
// MTG_EQUIV_FORCE_MERGE env override uses, so the two agree by construction.
//
// Both are folded into the discovery cache key and into bucket_fp, so changing the policy forces
// re-discovery and a chunk generated under one policy can never pool with a chunk generated under
// another.
//
// CONDITIONAL MERGE (optional third list, 2026-12-02, first used by Walls). A `merge` is
// unconditional: the two cards become one bucket in every hand. Some pairs are interchangeable only
// when the hand can cast either one -- Wall of Omens ({1}{W}) and Wall of Blossoms ({1}{G}) are the
// same 0/4 cantrip defender once both colours are reachable, and genuinely different when only one is.
// A conditional rule says exactly that:
//
//     "conditional_merge": [
//       { "cards":    ["Wall of Omens", "Wall of Blossoms"],
//         "requires": { "W": ["Plains", "Temple Garden", ...], "G": ["Forest", ...] },
//         "why":      "..." }
//     ]
//
// A hand composition (ANY size, so a bottomed sub-hand is re-tested on its own) is ELIGIBLE for a
// rule when it holds >= 1 of the rule's `cards` AND, for EVERY key of `requires`, >= 1 card from that
// key's list (one card may satisfy several keys). The table keeps every PHYSICAL bucket; eligible
// compositions that differ only in how the rule's cards split between its members SHARE rollout
// samples, with the physical member drawn by its exact hypergeometric weight (ExhaustiveKeep.cpp,
// the conditional alias). Ineligible compositions stay exact. The rule's own cards must each be their
// own physical bucket, and a `requires` list must cover whole buckets (validated after discovery's
// merges, ResolveConditionalMerge below). Folded into Canonical(), so editing a rule re-discovers and
// changes every journal / raw identity.

struct BucketPolicy
{
    struct Group
    {
        std::vector<std::string> cards;
        std::string              why;
    };
    // One conditional rule (see the header note). `requirements` is the JSON `requires` object,
    // key -> card names (std::map, so iteration -- and therefore the eligibility bits -- is sorted).
    struct ConditionalMerge
    {
        std::vector<std::string>                           cards;
        std::map<std::string, std::vector<std::string>>   requirements;
        std::string                                        why;
    };
    std::vector<Group> keep_apart;
    std::vector<Group> merge;
    std::vector<ConditionalMerge> conditional_merge;
    std::string        path;    // where it was loaded from; empty when the deck has no policy file

    bool Empty() const { return keep_apart.empty() && merge.empty() && conditional_merge.empty(); }

    // Must these two cards land in DIFFERENT buckets? True when any keep_apart group names both.
    bool MustKeepApart(const std::string& a, const std::string& b) const
    {
        if (a == b) { return false; }
        for (const Group& g : keep_apart)
        {
            const bool ha = std::find(g.cards.begin(), g.cards.end(), a) != g.cards.end();
            if (!ha) { continue; }
            if (std::find(g.cards.begin(), g.cards.end(), b) != g.cards.end()) { return true; }
        }
        return false;
    }

    // Order-insensitive text for fingerprinting and display: cards sorted within a group, groups
    // sorted, so reformatting the file or reordering its entries is not a policy change. `why` is
    // deliberately EXCLUDED -- editing a comment must not invalidate hours of generated cells.
    std::string Canonical() const
    {
        auto emit = [](const std::vector<Group>& gs, const char* tag)
        {
            std::vector<std::string> lines;
            for (const Group& g : gs)
            {
                std::vector<std::string> c = g.cards;
                std::sort(c.begin(), c.end());
                std::string s = tag;
                for (const std::string& n : c) { s += "|" + n; }
                lines.push_back(std::move(s));
            }
            std::sort(lines.begin(), lines.end());
            std::string out;
            for (const std::string& l : lines) { out += l + "\n"; }
            return out;
        };
        return emit(keep_apart, "apart") + emit(merge, "merge") + ConditionalCanonical();
    }

    // The conditional rules alone, in the same order-insensitive form (cards sorted, requirement
    // lists sorted, keys sorted by the map, rules sorted; `why` excluded). EMPTY when there are no
    // conditional rules, so every existing policy's Canonical() -- and with it every existing
    // discovery cache key -- is byte-identical to before. Also the payload ExhaustiveKeep folds into
    // the play digest, so a journal cannot resume or pool across a rule edit.
    std::string ConditionalCanonical() const
    {
        std::vector<std::string> lines;
        for (const ConditionalMerge& r : conditional_merge)
        {
            std::vector<std::string> c = r.cards;
            std::sort(c.begin(), c.end());
            std::string s = "cond";
            for (const std::string& n : c) { s += "|" + n; }
            for (const auto& [key, names] : r.requirements)
            {
                std::vector<std::string> v = names;
                std::sort(v.begin(), v.end());
                v.erase(std::unique(v.begin(), v.end()), v.end());
                s += "|req:" + key + "=";
                for (std::size_t i = 0; i < v.size(); ++i) { s += (i ? "," : "") + v[i]; }
            }
            lines.push_back(std::move(s));
        }
        std::sort(lines.begin(), lines.end());
        std::string out;
        for (const std::string& l : lines) { out += l + "\n"; }
        return out;
    }

    // Preserve the legacy wire bytes for ordinary names. Commas (or semicolons) inside a full
    // card name need structured groups: both Ulamogs have the SAME pre-comma name, so shortening
    // them to the legacy prefix would silently merge neither. JSON groups always match exactly.
    std::string MergeSpec() const
    {
        for (const Group& g : merge)
        {
            for (const std::string& n : g.cards)
            {
                if (n.find_first_of(",;") != std::string::npos)
                {
                    nlohmann::json groups = nlohmann::json::array();
                    for (const Group& mg : merge) { groups.push_back(mg.cards); }
                    return groups.dump();
                }
            }
        }
        std::string out;
        for (const Group& g : merge)
        {
            if (g.cards.empty()) { continue; }
            if (!out.empty()) { out += ";"; }
            for (std::size_t i = 0; i < g.cards.size(); ++i)
            { out += (i ? "," : "") + g.cards[i]; }
        }
        return out;
    }
};

// The production post-discovery union, also used on cached/incumbent raw classes. A JSON policy
// may be followed by ';' and a legacy environment override (main.cpp composes them that way).
// Keep legacy prefix matching unchanged; structured groups must never fall back to an ambiguous
// prefix or silently skip a misspelled full name.
inline void ApplyBucketMergeSpec(EquivReport& eq, const std::string& spec, std::ostream& os)
{
    struct MergeGroup { std::vector<std::string> cards; bool exact = false; };
    std::vector<MergeGroup> groups;
    std::istringstream input(spec);
    while (input >> std::ws && input.peek() != std::char_traits<char>::eof())
    {
        if (input.peek() == '[')
        {
            nlohmann::json js;
            input >> js;
            for (const auto& jg : js)
            {
                if (!jg.is_array() || jg.size() < 2)
                { throw std::runtime_error("bucket force-merge: JSON groups need at least 2 full card names"); }
                MergeGroup g;
                g.exact = true;
                for (const auto& jn : jg)
                {
                    if (!jn.is_string() || jn.get<std::string>().empty())
                    { throw std::runtime_error("bucket force-merge: JSON card names must be nonempty strings"); }
                    g.cards.push_back(jn.get<std::string>());
                }
                groups.push_back(std::move(g));
            }
            input >> std::ws;
            if (input.peek() == ';') { input.get(); }
            else if (input.peek() != std::char_traits<char>::eof())
            { throw std::runtime_error("bucket force-merge: expected ';' after JSON groups"); }
        }
        else
        {
            std::string text;
            std::getline(input, text, ';');
            std::istringstream legacy(text);
            MergeGroup g;
            std::string name;
            while (std::getline(legacy, name, ','))
            {
                const auto a = name.find_first_not_of(" \t");
                const auto b = name.find_last_not_of(" \t");
                if (a != std::string::npos) { g.cards.push_back(name.substr(a, b - a + 1)); }
            }
            groups.push_back(std::move(g));
        }
    }

    std::vector<char> removed(eq.classes.size(), 0);
    for (const MergeGroup& g : groups)
    {
        int keep_cls = -1;
        for (const std::string& nm : g.cards)
        {
            int found = -1;
            for (std::size_t c = 0; c < eq.classes.size(); ++c)
                if (!removed[c])
                    for (const std::string& mem : eq.classes[c].members)
                        if (mem == nm || (!g.exact && mem.substr(0, mem.find(',')) == nm))
                        { found = static_cast<int>(c); break; }
            if (found < 0)
            {
                if (g.exact)
                { throw std::runtime_error("bucket force-merge: full card name not found: '" + nm + "'"); }
                os << "[keepgen]   force-merge: card not found: '" << nm << "'\n";
                continue;
            }
            if (keep_cls < 0) { keep_cls = found; }
            else if (found != keep_cls)
            {
                for (const std::string& mem : eq.classes[found].members)
                { eq.classes[keep_cls].members.push_back(mem); }
                removed[found] = 1;
            }
        }
    }
    std::vector<EquivClass> kept;
    for (std::size_t c = 0; c < eq.classes.size(); ++c)
    { if (!removed[c]) { kept.push_back(std::move(eq.classes[c])); } }
    eq.classes = std::move(kept);
}

// `<stem>.buckets.json` beside the deck. Absent file == empty policy (every deck that has not made
// a ruling behaves exactly as before). A malformed file is a hard error rather than a silent empty
// policy: a typo must not quietly discard a decision the user made deliberately.
inline BucketPolicy LoadBucketPolicy(const std::filesystem::path& deck_path)
{
    BucketPolicy pol;
    const std::filesystem::path p =
        deck_path.parent_path() / (deck_path.stem().string() + ".buckets.json");
    if (!std::filesystem::exists(p)) { return pol; }
    pol.path = p.string();

    nlohmann::json j;
    { std::ifstream f(p); f >> j; }
    auto read = [&](const char* key, std::vector<BucketPolicy::Group>& into)
    {
        if (!j.contains(key)) { return; }
        if (!j[key].is_array())
        { throw std::runtime_error("bucket policy: '" + std::string(key) + "' must be an array (" + pol.path + ")"); }
        for (const auto& e : j[key])
        {
            BucketPolicy::Group g;
            g.cards = e.value("cards", std::vector<std::string>{});
            g.why   = e.value("why", std::string());
            if (g.cards.size() < 2)
            {
                throw std::runtime_error("bucket policy: every '" + std::string(key)
                                         + "' group needs at least 2 cards (" + pol.path + ")");
            }
            if (g.why.empty())
            {
                throw std::runtime_error("bucket policy: group [" + g.cards[0] + ", ...] has no 'why'."
                                         " Every ruling must record its reason (" + pol.path + ")");
            }
            into.push_back(std::move(g));
        }
    };
    read("keep_apart", pol.keep_apart);
    read("merge",      pol.merge);
    if (j.contains("conditional_merge"))
    {
        if (!j["conditional_merge"].is_array())
        { throw std::runtime_error("bucket policy: 'conditional_merge' must be an array (" + pol.path + ")"); }
        for (const auto& e : j["conditional_merge"])
        {
            BucketPolicy::ConditionalMerge r;
            r.cards = e.value("cards", std::vector<std::string>{});
            r.why   = e.value("why", std::string());
            const std::string first = r.cards.empty() ? std::string("?") : r.cards[0];
            if (r.cards.size() < 2)
            {
                throw std::runtime_error("bucket policy: every 'conditional_merge' rule needs at least 2"
                                         " cards (" + pol.path + ")");
            }
            if (std::set<std::string>(r.cards.begin(), r.cards.end()).size() != r.cards.size())
            {
                throw std::runtime_error("bucket policy: conditional_merge rule [" + first + ", ...]"
                                         " names a card twice (" + pol.path + ")");
            }
            if (r.why.empty())
            {
                throw std::runtime_error("bucket policy: conditional_merge rule [" + first + ", ...] has"
                                         " no 'why'. Every ruling must record its reason (" + pol.path + ")");
            }
            // A rule with no condition is an unconditional merge, which is what `merge` is for --
            // and a typo'd key ("require") must not silently turn a conditional ruling into one.
            if (!e.contains("requires") || !e["requires"].is_object() || e["requires"].empty())
            {
                throw std::runtime_error("bucket policy: conditional_merge rule [" + first + ", ...]"
                                         " needs a non-empty 'requires' object (use 'merge' for an"
                                         " unconditional merge) (" + pol.path + ")");
            }
            for (const auto& [key, jv] : e["requires"].items())
            {
                if (!jv.is_array() || jv.empty())
                {
                    throw std::runtime_error("bucket policy: conditional_merge rule [" + first + ", ...]"
                                             " requirement '" + key + "' must be a non-empty array of"
                                             " card names (" + pol.path + ")");
                }
                std::vector<std::string> names;
                for (const auto& jn : jv)
                {
                    if (!jn.is_string() || jn.get<std::string>().empty())
                    {
                        throw std::runtime_error("bucket policy: conditional_merge requirement '" + key
                                                 + "' holds a non-string or empty name (" + pol.path + ")");
                    }
                    names.push_back(jn.get<std::string>());
                }
                r.requirements[key] = std::move(names);
            }
            pol.conditional_merge.push_back(std::move(r));
        }
    }
    return pol;
}

// Reject a policy that names a card the deck does not contain -- otherwise a rename or a decklist
// edit silently turns a ruling into a no-op, which is the failure mode this file exists to prevent.
// `deck_cards` is the deck's DISTINCT card names.
inline void ValidateBucketPolicy(const BucketPolicy& pol, const std::vector<std::string>& deck_cards)
{
    if (pol.Empty()) { return; }
    auto known = [&](const std::string& n)
    { return std::find(deck_cards.begin(), deck_cards.end(), n) != deck_cards.end(); };
    auto require_known = [&](const std::string& n)
    {
        if (!known(n))
        {
            throw std::runtime_error("bucket policy names a card this deck does not contain: '"
                                     + n + "' (" + pol.path + "). Fix the name or remove the"
                                     " group -- a ruling that matches nothing is silently no"
                                     " ruling at all.");
        }
    };
    for (const std::vector<BucketPolicy::Group>* gs : { &pol.keep_apart, &pol.merge })
    {
        for (const BucketPolicy::Group& g : *gs)
        {
            for (const std::string& n : g.cards) { require_known(n); }
        }
    }
    // Conditional rules: every name must exist, a rule's own cards may not double as anyone's
    // requirement (folding them would then change what satisfied that requirement), and no card may
    // belong to two rules (the folds would overlap). The BUCKET-level checks need discovery's output
    // and live in ResolveConditionalMerge.
    std::set<std::string> rule_cards, req_cards;
    for (const BucketPolicy::ConditionalMerge& r : pol.conditional_merge)
    {
        for (const std::string& n : r.cards)
        {
            require_known(n);
            if (!rule_cards.insert(n).second)
            {
                throw std::runtime_error("bucket policy: '" + n + "' is a member of two conditional_merge"
                                         " rules (" + pol.path + ")");
            }
        }
        for (const auto& [key, names] : r.requirements)
        {
            for (const std::string& n : names) { require_known(n); req_cards.insert(n); }
        }
    }
    for (const std::string& n : rule_cards)
    {
        if (req_cards.count(n))
        {
            throw std::runtime_error("bucket policy: '" + n + "' is both a conditional_merge member and"
                                     " a 'requires' card (" + pol.path + "). A merged card cannot also"
                                     " be what decides whether the merge applies.");
        }
    }
}

// ---- Conditional merge, resolved onto PHYSICAL buckets -----------------------------------------
// Discovery (plus `merge`) yields the physical buckets; a conditional rule is then re-expressed on
// bucket indices. Everything the generator needs per hand composition is a pure function of these.
struct ConditionalAliasRule
{
    std::vector<int>              members;    // physical bucket of each rule card, in file order
    std::vector<std::vector<int>> reqs;       // per requirement key (sorted key order): buckets
};

// `bucket_members[b]` = the card names in physical bucket b. Throws (with the reason) when a rule
// cannot be applied soundly to this bucketing.
inline std::vector<ConditionalAliasRule> ResolveConditionalMerge(
    const BucketPolicy& pol, const std::vector<std::vector<std::string>>& bucket_members)
{
    std::map<std::string, int> bucket_of;
    for (std::size_t b = 0; b < bucket_members.size(); ++b)
        for (const std::string& n : bucket_members[b]) { bucket_of[n] = static_cast<int>(b); }
    auto find = [&](const std::string& n) -> int
    {
        auto it = bucket_of.find(n);
        if (it == bucket_of.end())
        {
            throw std::runtime_error("conditional_merge: '" + n + "' is in no bucket (" + pol.path + ")");
        }
        return it->second;
    };
    std::vector<ConditionalAliasRule> out;
    std::set<int> all_members;
    for (const BucketPolicy::ConditionalMerge& r : pol.conditional_merge)
    {
        ConditionalAliasRule ar;
        for (const std::string& n : r.cards)
        {
            const int b = find(n);
            // A member must be its OWN bucket: folding a bucket that also holds some other card would
            // merge that card conditionally too, which nobody ruled on.
            if (bucket_members[static_cast<std::size_t>(b)].size() != 1)
            {
                std::string with;
                for (const std::string& m : bucket_members[static_cast<std::size_t>(b)])
                { if (m != n) { with += (with.empty() ? "" : ", ") + m; } }
                throw std::runtime_error("conditional_merge: '" + n + "' shares physical bucket " +
                                         std::to_string(b) + " with " + with + " -- a conditionally"
                                         " merged card must be its own bucket (" + pol.path + ")");
            }
            if (!all_members.insert(b).second)
            {
                throw std::runtime_error("conditional_merge: bucket of '" + n + "' is a member of two"
                                         " rules (" + pol.path + ")");
            }
            ar.members.push_back(b);
        }
        for (const auto& [key, names] : r.requirements)
        {
            const std::set<std::string> listed(names.begin(), names.end());
            std::set<int> bs;
            for (const std::string& n : names) { bs.insert(find(n)); }
            // A bucket half in / half out of a requirement is ambiguous: the composition counts the
            // bucket, not the card, so the generator could not tell whether it satisfies the key.
            for (int b : bs)
            {
                for (const std::string& m : bucket_members[static_cast<std::size_t>(b)])
                {
                    if (!listed.count(m))
                    {
                        throw std::runtime_error("conditional_merge: requirement '" + key + "' lists part"
                                                 " of physical bucket " + std::to_string(b) + " but not '"
                                                 + m + "' -- a requirement must cover whole buckets ("
                                                 + pol.path + ")");
                    }
                }
            }
            ar.reqs.emplace_back(bs.begin(), bs.end());
        }
        out.push_back(std::move(ar));
    }
    // Members vs requirements at bucket level (the name-level check is in ValidateBucketPolicy; this
    // also catches a requirement naming a card that shares a member's bucket).
    for (const ConditionalAliasRule& ar : out)
        for (const std::vector<int>& req : ar.reqs)
            for (int b : req)
                if (all_members.count(b))
                {
                    throw std::runtime_error("conditional_merge: physical bucket " + std::to_string(b) +
                                             " is both a rule member and a requirement (" + pol.path + ")");
                }
    return out;
}

// Does composition `h` (count per physical bucket) satisfy the rule? >= 1 member card, and >= 1 card
// of EVERY requirement (one card may satisfy several).
inline bool ConditionalAliasEligible(const ConditionalAliasRule& r, const std::vector<int>& h)
{
    int held = 0;
    for (int b : r.members) { held += h[static_cast<std::size_t>(b)]; }
    if (held == 0) { return false; }
    for (const std::vector<int>& req : r.reqs)
    {
        int n = 0;
        for (int b : req) { n += h[static_cast<std::size_t>(b)]; }
        if (n == 0) { return false; }
    }
    return true;
}

// The SHARING key of composition `h`: every eligible rule's member counts folded into its first
// member, then one eligibility bit per rule. Two compositions share rollout samples iff their keys
// are equal, i.e. they are identical except for how an eligible rule's cards split among its members
// (the bits keep an ineligible composition from ever colliding with an eligible one).
inline std::vector<int> ConditionalAliasKey(const std::vector<ConditionalAliasRule>& rules,
                                            const std::vector<int>& h)
{
    std::vector<int> key = h;
    for (const ConditionalAliasRule& r : rules)
    {
        const bool ok = ConditionalAliasEligible(r, h);
        if (ok)
        {
            const std::size_t first = static_cast<std::size_t>(r.members.front());
            for (std::size_t i = 1; i < r.members.size(); ++i)
            {
                const std::size_t m = static_cast<std::size_t>(r.members[i]);
                key[first] += key[m];
                key[m] = 0;
            }
        }
        key.push_back(ok ? 1 : 0);
    }
    return key;
}

inline void PrintBucketPolicy(std::ostream& os, const BucketPolicy& pol)
{
    if (pol.Empty()) { return; }
    os << "  bucket policy   : " << pol.path << "\n";
    for (const BucketPolicy::Group& g : pol.keep_apart)
    {
        os << "     keep apart   :";
        for (std::size_t i = 0; i < g.cards.size(); ++i) { os << (i ? " / " : " ") << g.cards[i]; }
        os << "\n                     (" << g.why << ")\n";
    }
    for (const BucketPolicy::Group& g : pol.merge)
    {
        os << "     merge        :";
        for (std::size_t i = 0; i < g.cards.size(); ++i) { os << (i ? " / " : " ") << g.cards[i]; }
        os << "\n                     (" << g.why << ")\n";
    }
    for (const BucketPolicy::ConditionalMerge& r : pol.conditional_merge)
    {
        os << "     cond. merge  :";
        for (std::size_t i = 0; i < r.cards.size(); ++i) { os << (i ? " / " : " ") << r.cards[i]; }
        os << "\n                     when";
        bool first = true;
        for (const auto& [key, names] : r.requirements)
        { os << (first ? " " : " AND ") << key << " (" << names.size() << " cards)"; first = false; }
        os << "\n                     (" << r.why << ")\n";
    }
}
