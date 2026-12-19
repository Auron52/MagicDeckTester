#pragma once
#include "GameState.h"
#include "TriadPermissions.h"
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

// Owns only the announced physical card and its stack entry. Other payment
// effects are never undone here: hosts must certify remaining costs before
// committing an irreversible payment. No priority is granted during this scope.
class CastAnnouncement
{
public:
    enum class Zone { Hand, LibraryTop, Exile };
private:
    GameState& state_;
    int controller_;
    Zone zone_;
    Card physical_;
    std::size_t source_position_ = 0;
    std::optional<Library> library_before_;
    std::optional<Library> library_after_;
    std::vector<std::pair<std::size_t, GameState::ExilePlayPermission>> grants_;
    std::uint8_t previous_mask_ = 0;
    std::uint8_t previous_top_visibility_ = 0;
    bool active_ = false;
    bool committed_ = false;

    auto OwnEntry()
    {
        return std::find_if(state_.stack.begin(), state_.stack.end(), [&](const StackEntry& entry)
        {
            return entry.casting_announcement && entry.controller_index == controller_
                && entry.source.m_number == physical_.m_number;
        });
    }
    void RestoreVisibility()
    {
        state_.casting_library_mask = previous_mask_;
        state_.players[controller_].library.RestoreCastingTopVisibility(previous_top_visibility_);
    }
    void RemoveEntry()
    {
        const auto entry = OwnEntry();
        if (entry != state_.stack.end()) { state_.stack.erase(entry); }
    }
public:
    CastAnnouncement(GameState& state, const Card& source, Zone zone, StackEntry entry)
        : state_(state), controller_(state.active_player_index), zone_(zone), physical_(source)
    {
        if (controller_ < 0 || controller_ > 1) { return; }
        // An ordinary spell cannot be announced from inside payment. Keeping
        // this explicit also prevents a nested scope from stealing an entry.
        if (std::any_of(state.stack.begin(), state.stack.end(),
            [](const StackEntry& e) { return e.casting_announcement; })) { return; }
        auto& player = state.players[controller_];
        auto& source_cards = zone == Zone::Exile ? state.exile : player.hand;
        auto source_it = source_cards.end();
        if (zone == Zone::LibraryTop)
        {
            const Library& library = player.library;
            if (library.empty() || library.front().m_number != source.m_number
                || library.front().m_name != source.m_name) { return; }
            library_before_.emplace(library);
            // Prepare all owning copies before mutating the actual zone.
            library_after_.emplace(library);
            library_after_->DrawTop();
        }
        else
        {
            source_it = std::find_if(source_cards.begin(), source_cards.end(),
                [&](const Card& c) { return c.m_number == source.m_number && c.m_name == source.m_name; });
            if (source_it == source_cards.end()) { return; }
            source_position_ = static_cast<std::size_t>(source_it - source_cards.begin());
            if (zone == Zone::Exile)
            {
                if (!ExilePermissionFor(state, controller_, source.m_number)) { return; }
                for (std::size_t i = 0; i != state.exile_play_permissions.size(); ++i)
                {
                    const auto& grant = state.exile_play_permissions[i];
                    if (grant.card_number == source.m_number) { grants_.emplace_back(i, grant); }
                }
            }
        }
        entry.casting_announcement = true;
        entry.controller_index = controller_;
        entry.source.PreservePhysicalIdentityFrom(physical_);
        // Allocation failure leaves the source untouched.
        state.stack.reserve(state.stack.size() + 1);
        previous_mask_ = state.casting_library_mask;
        previous_top_visibility_ = player.library.BeginCastingTopVisibility();
        state.casting_library_mask |= 1u << controller_;
        if (zone == Zone::LibraryTop)
        {
            player.library.DrawTop();
            library_after_->BeginCastingTopVisibility();
            // Its physical pop was prepared above, so only mirror the latch.
            library_after_->RestoreCastingTopVisibility(3);
        }
        else
        {
            source_cards.erase(source_it);
            if (zone == Zone::Exile)
            {
                std::erase_if(state.exile_play_permissions,
                    [&](const auto& grant) { return grant.card_number == physical_.m_number; });
            }
        }
        state.stack.push_back(std::move(entry));
        active_ = true;
    }
    CastAnnouncement(const CastAnnouncement&) = delete;
    CastAnnouncement& operator=(const CastAnnouncement&) = delete;
    bool Active() const { return active_; }
    const Card& Physical() const { return physical_; }
    // Mode/target values may be finalized before payment; the original physical
    // identity is retained even when entry.source is a kicked/adventure face.
    bool SetEntry(StackEntry entry)
    {
        if (!active_ || OwnEntry() == state_.stack.end()) { return false; }
        entry.casting_announcement = true;
        entry.controller_index = controller_;
        entry.source.PreservePhysicalIdentityFrom(physical_);
        *OwnEntry() = std::move(entry);
        return true;
    }
    bool Commit()
    {
        if (!active_ || OwnEntry() == state_.stack.end()) { return false; }
        OwnEntry()->casting_announcement = false;
        committed_ = true;
        RestoreVisibility();
        return true;
    }
    // The rollout resolves the already announced spell inline. Remove precisely
    // its own entry after payment, retaining every unrelated pending entry.
    bool CommitForInlineResolution()
    {
        if (!active_ || OwnEntry() == state_.stack.end()) { return false; }
        RemoveEntry();
        committed_ = true;
        RestoreVisibility();
        return true;
    }
    ~CastAnnouncement()
    {
        if (!active_ || committed_) { return; }
        RemoveEntry();
        const bool library_unchanged = zone_ == Zone::LibraryTop
            && state_.players[controller_].library == *library_after_;
        RestoreVisibility();
        if (zone_ == Zone::LibraryTop)
        {
            Library& library = state_.players[controller_].library;
            if (library_unchanged) { library = std::move(*library_before_); }
            else { library.insert(library.begin(), physical_); }
        }
        else
        {
            auto& cards = zone_ == Zone::Exile ? state_.exile : state_.players[controller_].hand;
            cards.insert(cards.begin() + std::min(source_position_, cards.size()), physical_);
            for (const auto& [position, grant] : grants_)
            {
                auto& grants = state_.exile_play_permissions;
                grants.insert(grants.begin() + std::min(position, grants.size()), grant);
            }
        }
    }
};
