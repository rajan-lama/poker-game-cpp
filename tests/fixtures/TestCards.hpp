#pragma once

#include "poker/domain/Card.hpp"

#include <array>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace poker::testing
{
    /// Parses a card such as "As", "Td", "2h" (rank 2-9 T J Q K A, suit h d c s).
    inline domain::Card card(std::string_view text)
    {
        if (text.size() != 2)
        {
            throw std::invalid_argument("bad card: " + std::string(text));
        }
        constexpr std::string_view RANKS = "23456789TJQKA";
        constexpr std::string_view SUITS = "hdcs";
        const auto rank = RANKS.find(text[0]);
        const auto suit = SUITS.find(text[1]);
        if (rank == std::string_view::npos || suit == std::string_view::npos)
        {
            throw std::invalid_argument("bad card: " + std::string(text));
        }
        return domain::Card(static_cast<domain::Suit>(suit), static_cast<domain::Rank>(rank + 2));
    }

    /// Parses a space-separated list: "As Kd 5h".
    inline std::vector<domain::Card> cards(std::string_view text)
    {
        std::vector<domain::Card> out;
        std::istringstream stream{std::string(text)};
        std::string token;
        while (stream >> token)
        {
            out.push_back(card(token));
        }
        return out;
    }

    /// Parses exactly five cards.
    inline std::array<domain::Card, 5> hand5(std::string_view text)
    {
        const auto parsed = cards(text);
        if (parsed.size() != 5)
        {
            throw std::invalid_argument("expected five cards: " + std::string(text));
        }
        return {parsed[0], parsed[1], parsed[2], parsed[3], parsed[4]};
    }
}
