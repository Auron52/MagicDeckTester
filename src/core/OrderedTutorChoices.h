#pragma once
#include "OrderedTutorPackages.h"
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

// Literal resolution-time pins. This transport deliberately does not choose a default,
// mutate a library, or claim that an unbound resolution has been searched.
namespace orderedtutor
{
struct Source
{
    int controller = 0;
    int card_number = 0;
    std::string name;
    bool operator==(const Source&) const = default;
};
struct Pin
{
    Source source;
    std::string package;   // Encode({}) is explicit fail-to-find, not an absent pin
    bool operator==(const Pin&) const = default;
};
struct Offer
{
    bool pending = false;
    Source source;
    std::vector<std::string> packages;
};
enum class PinStatus { Bound, Unbound, Stale };
struct PinRead
{
    PinStatus status = PinStatus::Unbound;
    const std::string* package = nullptr;
};

struct Cursor
{
    const std::vector<Pin>& pins;
    std::size_t next = 0;
    bool stale = false;
    Offer* first_unbound = nullptr;

    explicit Cursor(const std::vector<Pin>& values, Offer* offer = nullptr)
        : pins(values), first_unbound(offer) {}

    PinRead Read(const Source& source, const std::vector<std::string>& legal)
    {
        if (stale) { return {PinStatus::Stale, nullptr}; }
        if (next > pins.size()) { stale = true; return {PinStatus::Stale, nullptr}; }
        if (next >= pins.size())
        {
            if (first_unbound != nullptr && !first_unbound->pending)
            { *first_unbound = {true, source, legal}; }
            return {PinStatus::Unbound, nullptr};
        }
        const Pin& pin = pins[next];
        if (!(pin.source == source) || !IsPackage(pin.package)
            || std::find(legal.begin(), legal.end(), pin.package) == legal.end())
        {
            stale = true;
            return {PinStatus::Stale, nullptr};   // never clamp/reinterpret a stale package
        }
        ++next;
        return {PinStatus::Bound, &pin.package};
    }

    // Muted recomputes restore the cursor and first-offer capture exactly as a cache hit would.
    struct Mark { std::size_t next; bool stale; bool offer_pending; };
    Mark Save() const
    { return {next, stale, first_unbound != nullptr && first_unbound->pending}; }
    void Restore(const Mark& m)
    {
        next = m.next;
        stale = m.stale;
        if (first_unbound != nullptr && !m.offer_pending) { *first_unbound = {}; }
    }
};

struct Scope;
inline thread_local Scope* current_scope = nullptr;
struct Scope
{
    Scope* previous;
    Cursor& cursor;
    explicit Scope(Cursor& value) : previous(current_scope), cursor(value)
    { current_scope = this; }
    ~Scope() { current_scope = previous; }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};
inline Cursor* CurrentCursor()
{ return current_scope != nullptr ? &current_scope->cursor : nullptr; }

// Exact bytes for plan identities and the live remaining-suffix key. Length prefixes protect
// embedded package separators and different event boundaries; callers fold every returned byte.
inline std::string PinIdentity(const std::vector<Pin>& pins, std::size_t next = 0)
{
    std::string out;
    const auto field = [&](const std::string& value)
    { out += std::to_string(value.size()); out += ':'; out += value; };
    field(std::to_string(next));
    field(std::to_string(pins.size()));
    for (std::size_t i = next; i < pins.size(); ++i)
    {
        field(std::to_string(pins[i].source.controller));
        field(std::to_string(pins[i].source.card_number));
        field(pins[i].source.name);
        field(pins[i].package);
    }
    return out;
}
}   // namespace orderedtutor
