#pragma once
// The ordered NAME PACKAGE encoding of core/CastDiscard.h (bottom card first): a leading kMarker byte, names separated by
// kSep. Split out (Recursion I3) so SpellEffects.h can read a package pinned on an ETB rummage (Celes / Cavalier of
// Flame) without including CastDiscard.h (which includes SpellEffects.h).
#include <string>
#include <vector>

namespace castdiscard
{
constexpr char kMarker = '\x1d';
constexpr char kSep    = '\x1f';

inline std::string Encode(const std::vector<std::string>& names)
{
    std::string out(1, kMarker);
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        if (i) { out.push_back(kSep); }
        out += names[i];
    }
    return out;
}
inline bool IsPackage(const std::string& s) { return !s.empty() && s.front() == kMarker; }
inline std::vector<std::string> Decode(const std::string& s)
{
    std::vector<std::string> names;
    if (!IsPackage(s) || s.size() == 1) { return names; }
    for (std::size_t p = 1; p <= s.size();)
    {
        const std::size_t e = s.find(kSep, p);
        names.push_back(s.substr(p, e == std::string::npos ? std::string::npos : e - p));
        if (e == std::string::npos) { break; }
        p = e + 1;
    }
    return names;
}
} // namespace castdiscard
