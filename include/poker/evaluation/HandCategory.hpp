#pragma once

#include <cstdint>
#include <string_view>

namespace poker::evaluation
{
    /// Poker hand categories, weakest to strongest. A Royal Flush is not a
    /// category: it is an Ace-high StraightFlush (DECISIONS.md D-05).
    enum class HandCategory : std::uint8_t
    {
        HighCard = 1,
        OnePair,
        TwoPair,
        ThreeOfAKind,
        Straight,
        Flush,
        FullHouse,
        FourOfAKind,
        StraightFlush
    };

    [[nodiscard]] constexpr std::string_view categoryName(HandCategory category) noexcept
    {
        switch (category)
        {
        case HandCategory::HighCard:      return "High Card";
        case HandCategory::OnePair:       return "One Pair";
        case HandCategory::TwoPair:       return "Two Pair";
        case HandCategory::ThreeOfAKind:  return "Three of a Kind";
        case HandCategory::Straight:      return "Straight";
        case HandCategory::Flush:         return "Flush";
        case HandCategory::FullHouse:     return "Full House";
        case HandCategory::FourOfAKind:   return "Four of a Kind";
        case HandCategory::StraightFlush: return "Straight Flush";
        }
        return "Unknown";
    }
}
