#pragma once

#include "poker/domain/Card.hpp"
#include "poker/evaluation/HandCategory.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace poker::evaluation
{
    /// Immutable result of evaluating five cards.
    ///
    /// `comparisonRanks` are the tie-break values in priority order, and are
    /// all the comparator uses besides the category:
    ///   StraightFlush / Straight : [high card]   (Five for an Ace-low straight)
    ///   FourOfAKind              : [quad, kicker]
    ///   FullHouse                : [trips, pair]
    ///   Flush / HighCard         : five ranks, high to low
    ///   ThreeOfAKind             : [trips, kicker, kicker]
    ///   TwoPair                  : [high pair, low pair, kicker]
    ///   OnePair                  : [pair, kicker, kicker, kicker]
    /// Suits never appear in the comparison values.
    class HandEvaluationResult
    {
    public:
        /// Throws std::invalid_argument unless 1 to 5 comparison ranks are given.
        HandEvaluationResult(HandCategory category,
                             std::span<const domain::Rank> comparisonRanks,
                             std::array<domain::Card, 5> selectedCards);

        [[nodiscard]] HandCategory getCategory() const noexcept { return category_; }

        [[nodiscard]] std::span<const domain::Rank> getComparisonRanks() const noexcept
        {
            return {ranks_.data(), rankCount_};
        }

        /// The five cards that make the hand, ordered by significance
        /// (e.g. trips before kickers; five-high straights run 5,4,3,2,A).
        [[nodiscard]] const std::array<domain::Card, 5>& getSelectedCards() const noexcept { return cards_; }

        /// Human-readable name. An Ace-high straight flush is shown as "Royal Flush".
        [[nodiscard]] std::string_view displayName() const noexcept;

    private:
        HandCategory category_;
        std::array<domain::Rank, 5> ranks_{};
        std::size_t rankCount_;
        std::array<domain::Card, 5> cards_;
    };
}
