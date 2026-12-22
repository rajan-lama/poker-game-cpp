#include "poker/evaluation/HandEvaluationResult.hpp"

#include <algorithm>
#include <stdexcept>

namespace poker::evaluation
{
    HandEvaluationResult::HandEvaluationResult(HandCategory category,
                                               std::span<const domain::Rank> comparisonRanks,
                                               std::array<domain::Card, 5> selectedCards)
        : category_(category), rankCount_(comparisonRanks.size()), cards_(selectedCards)
    {
        if (comparisonRanks.empty() || comparisonRanks.size() > ranks_.size())
        {
            throw std::invalid_argument("HandEvaluationResult: expected 1 to 5 comparison ranks");
        }
        std::copy(comparisonRanks.begin(), comparisonRanks.end(), ranks_.begin());
    }

    std::string_view HandEvaluationResult::displayName() const noexcept
    {
        if (category_ == HandCategory::StraightFlush && ranks_[0] == domain::Rank::Ace)
        {
            return "Royal Flush";
        }
        return categoryName(category_);
    }
}
