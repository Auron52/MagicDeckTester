#pragma once
#include "GameEngine.h"
#include "../ai/TurnSolver.h"
#include "../ai/ManaPayment.h"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <utility>

// Entire choices are owned. No borrowed menu/Action/string pointer survives a
// decision, and an empty prefix never silently supplies a default pass.
struct UpkeepResponseChoice
{
    enum class Kind { Pass, Spell, Activation, Mana, MiracleAccept, MiracleDecline, LandSearch };
    Kind kind = Kind::Pass;
    Action action;
    TurnSolver::PreTap mana;
    int card_number = 0;
    int search_pin = -1;
    int entry_pin = -1;
    int shock_choice = -1;
    bool operator==(const UpkeepResponseChoice&) const = default;
};
struct UpkeepResponseScript
{
    std::vector<UpkeepResponseChoice> choices;
};

inline std::vector<UpkeepResponseChoice> CollectUpkeepResponses(const GameState& state)
{
    if (state.phase != Phase::Beginning || state.step != Step::Upkeep) { return {}; }
    using Choice = UpkeepResponseChoice;
    std::vector<Choice> out;
    const int miracle = GameEngine::UpkeepMiracleCard(state);
    if (miracle != 0)
    {
        Choice decline; decline.kind = Choice::Kind::MiracleDecline; decline.card_number = miracle;
        out.push_back(decline);
        Choice accept = decline; accept.kind = Choice::Kind::MiracleAccept;
        out.push_back(std::move(accept));
        return out;
    }
    const auto searches = GameEngine::UpkeepLandSearchChoices(state);
    if (searches.empty()) { out.push_back(Choice{}); }
    else
    {
        for (const auto& search : searches)
        {
            Choice choice; choice.kind = Choice::Kind::LandSearch; choice.search_pin = search.search_pin;
            choice.entry_pin = search.entry_pin; choice.shock_choice = search.shock_choice;
            out.push_back(std::move(choice));
        }
    }
    for (const Action& action : GameEngine::UpkeepSpellOptions(state))
    {
        Choice choice; choice.kind = Choice::Kind::Spell; choice.action = action;
        out.push_back(std::move(choice));
    }
    for (const Action& action : GameEngine::UpkeepActivationOptions(state))
    {
        Choice choice; choice.kind = Choice::Kind::Activation; choice.action = action;
        out.push_back(std::move(choice));
    }
    for (const Permanent& source : state.battlefield)
    {
        if (source.controller_index != state.active_player_index || source.card.m_number <= 0) { continue; }
        const auto offer = HumanPreTapOfferFor(state, source);
        if (offer.route == HumanPreTapOffer::Route::None) { continue; }
        std::vector<std::string> faces = offer.fed_faces;
        for (const char face : offer.free_faces) { faces.emplace_back(1, face); }
        const auto auras = HumanPreTapAuraFaces(state, source, offer);
        for (const std::string& face : faces)
        {
            std::vector<std::string> tokens{ "tap=" + source.card.m_name.str() + "#"
                + std::to_string(source.card.m_number) + ":" + face };
            for (const auto& aura : auras)
            {
                std::vector<std::string> expanded;
                for (const std::string& token : tokens)
                { for (const char color : aura.faces) { expanded.push_back(token + "+" + color); } }
                tokens = std::move(expanded);
            }
            for (const std::string& token : tokens)
            {
                Choice choice; choice.kind = Choice::Kind::Mana;
                if (!ParseHumanPreTapToken(token, choice.mana)) { continue; }
                if (std::find(out.begin(), out.end(), choice) == out.end())
                { out.push_back(std::move(choice)); }
            }
        }
    }
    return out;
}

enum class UpkeepResponseResult { NeedChoice, Complete, Invalid };
// A prefix runner for the shared host. NeedChoice is an uncovered decision,
// never a scored state. The search can branch lazily on the returned owned menu;
// the viewer can return it to the human. There is no depth/width/sequence cap.
inline UpkeepResponseResult ApplyUpkeepResponsePrefix(GameState& state, GameEngine& game,
    const UpkeepResponseScript& script, std::vector<UpkeepResponseChoice>* next = nullptr)
{
    using Kind = UpkeepResponseChoice::Kind;
    if (state.phase != Phase::Beginning || state.step != Step::Upkeep)
    { return UpkeepResponseResult::Invalid; }
    for (std::size_t i = 0; i < script.choices.size(); ++i)
    {
        const auto& choice = script.choices[i];
        const auto menu = CollectUpkeepResponses(state);
        if (std::find(menu.begin(), menu.end(), choice) == menu.end())
        { return UpkeepResponseResult::Invalid; }
        bool ok = false;
        switch (choice.kind)
        {
            case Kind::Pass:
                if (state.stack.empty())
                { return i + 1 == script.choices.size() ? UpkeepResponseResult::Complete
                                                       : UpkeepResponseResult::Invalid; }
                ok = game.PassUpkeepPriority(state); break;
            case Kind::Spell: ok = game.AnnounceUpkeepSpell(state, choice.action); break;
            case Kind::Activation: ok = game.ActivateUpkeepResponse(state, choice.action); break;
            case Kind::Mana: ok = ApplyEnginePreTap(state, choice.mana).empty(); break;
            case Kind::MiracleAccept: ok = game.AnnounceUpkeepMiracle(state, choice.card_number); break;
            case Kind::MiracleDecline: ok = game.ChooseUpkeepMiracle(state, choice.card_number, false); break;
            case Kind::LandSearch: ok = game.ResolveUpkeepLandSearch(state, choice.search_pin, choice.entry_pin, choice.shock_choice); break;
        }
        if (!ok) { return UpkeepResponseResult::Invalid; }
    }
    if (next) { *next = CollectUpkeepResponses(state); }
    return UpkeepResponseResult::NeedChoice;
}
