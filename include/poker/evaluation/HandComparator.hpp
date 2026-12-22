#pragma once

#include "poker/evaluation/HandEvaluationResult.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace poker::evaluation
{
    enum class ComparisonResult
    {
        FirstWins,
        SecondWins,
        Tie
    };

    /// Compares evaluated hands by category, then by comparison ranks.
    /// Suits never break ties: identical rank values are a Tie.
    class HandComparator
    {
    public:
        [[nodiscard]] static ComparisonResult compare(const HandEvaluationResult& first,
                                                      const HandEvaluationResult& second) noexcept;

        /// Indices of every hand that ties for the strongest. Empty input gives an
        /// empty result; a single winner gives one index.
        [[nodiscard]] static std::vector<std::size_t> determineWinners(
            std::span<const HandEvaluationResult> hands);
    };
}
