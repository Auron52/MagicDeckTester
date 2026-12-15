#pragma once
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

// An ordered, up-to-N top-of-library search. Names fold interchangeable library
// copies, but multiplicity and every top-first permutation remain distinct.
// A separate marker keeps these pins out of Revelation's unordered wave axis.
namespace orderedtutor
{
inline std::string Encode(const std::vector<std::string>& names)
{
    std::string out(1, '\x1e');
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        if (i) { out.push_back('\x1f'); }
        out += names[i];
    }
    return out;
}
inline bool IsPackage(const std::string& encoded)
{ return !encoded.empty() && encoded.front() == '\x1e'; }
inline std::vector<std::string> Decode(const std::string& encoded)
{
    std::vector<std::string> names;
    if (!IsPackage(encoded)) { return names; }
    for (std::size_t p = 1; p < encoded.size();)
    {
        const std::size_t e = encoded.find('\x1f', p);
        names.push_back(encoded.substr(p, e == std::string::npos ? e : e - p));
        if (e == std::string::npos) { break; }
        p = e + 1;
    }
    return names;
}

inline std::vector<std::string> Enumerate(std::vector<std::pair<std::string, int>> counts, int maximum)
{
    std::vector<std::string> out;
    std::vector<std::string> picked;
    const auto visit = [&](const auto& self) -> void
    {
        out.push_back(Encode(picked));   // includes fail-to-find and every shorter selection
        if (static_cast<int>(picked.size()) >= std::max(0, maximum)) { return; }
        for (auto& entry : counts)
        {
            if (entry.second <= 0) { continue; }
            --entry.second;
            picked.push_back(entry.first);
            self(self);
            picked.pop_back();
            ++entry.second;
        }
    };
    visit(visit);
    return out;
}
}   // namespace orderedtutor
