#pragma once
// A hand / library / graveyard card as a real game holds it: the name and nothing else (DeckLoader::MakePlaceholder).
// Use it for every zone a test fills; a definition's card there hides raw type reads (test/lib/zone_card_read_check.py).
#include "deck/DeckLoader.h"
#include <string>

inline Card NameOnly(const std::string& name, int number)
{
    Card c = DeckLoader::MakePlaceholder(name);
    c.m_number = number;
    return c;
}
