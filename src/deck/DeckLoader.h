#pragma once
#include "../core/Card.h"
#include <vector>
#include <filesystem>

struct Decklist
{
    std::vector<Card> mainboard;   // one Card per copy (60 entries for a standard 60-card deck)
    std::vector<Card> sideboard;
};

class DeckLoader
{
public:
    // Detects format by extension: .cod -> Cockatrice XML; anything else -> plain text.
    // Throws std::runtime_error on missing file or parse failure.
    static Decklist LoadFromFile(const std::filesystem::path& path);

    // Returns a placeholder Card with only name set.
    // Types, cost, colours and text stay empty on it: read them through ZoneCard (core/SpellEffects.h).
    static Card MakePlaceholder(const std::string& name);

private:
    static Decklist LoadTextFile(const std::filesystem::path& path);
    static Decklist LoadCockatrice(const std::filesystem::path& path);
    static void AppendCards(std::vector<Card>& target, const std::string& name, int count);
};
