#include "poker/domain/Card.hpp"

#include <algorithm>
#include <stdexcept>
#include <string_view>

namespace poker::domain
{
    namespace
    {
        constexpr char rankSymbol(Rank rank)
        {
            constexpr std::string_view SYMBOLS = "23456789TJQKA";
            return SYMBOLS[static_cast<std::size_t>(rank) - static_cast<std::size_t>(Rank::Two)];
        }

        constexpr char suitSymbol(Suit suit)
        {
            constexpr std::string_view SYMBOLS = "hdcs";
            return SYMBOLS[static_cast<std::size_t>(suit)];
        }
    }

    Card::Card(Suit suit, Rank rank) : suit_(suit), rank_(rank)
    {
        if (std::find(ALL_SUITS.begin(), ALL_SUITS.end(), suit) == ALL_SUITS.end())
        {
            throw std::invalid_argument("Card: invalid suit");
        }
        if (std::find(ALL_RANKS.begin(), ALL_RANKS.end(), rank) == ALL_RANKS.end())
        {
            throw std::invalid_argument("Card: invalid rank");
        }
    }

    std::string Card::toString() const
    {
        return std::string{rankSymbol(rank_), suitSymbol(suit_)};
    }
}
