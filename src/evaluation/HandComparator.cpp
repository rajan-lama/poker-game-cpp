#include "poker/evaluation/HandComparator.hpp"

namespace poker::evaluation
{
    ComparisonResult HandComparator::compare(const HandEvaluationResult& first,
                                             const HandEvaluationResult& second) noexcept
    {
        if (first.getCategory() != second.getCategory())
        {
            return first.getCategory() > second.getCategory() ? ComparisonResult::FirstWins
                                                              : ComparisonResult::SecondWins;
        }

        const auto a = first.getComparisonRanks();
        const auto b = second.getComparisonRanks();
        const std::size_t common = a.size() < b.size() ? a.size() : b.size();
        for (std::size_t i = 0; i < common; ++i)
        {
            if (a[i] != b[i])
            {
                return a[i] > b[i] ? ComparisonResult::FirstWins : ComparisonResult::SecondWins;
            }
        }
        return ComparisonResult::Tie;
    }

    std::vector<std::size_t> HandComparator::determineWinners(std::span<const HandEvaluationResult> hands)
    {
        std::vector<std::size_t> winners;
        for (std::size_t i = 0; i < hands.size(); ++i)
        {
            if (winners.empty())
            {
                winners.push_back(i);
                continue;
            }
            switch (compare(hands[i], hands[winners.front()]))
            {
            case ComparisonResult::FirstWins:
                winners.assign(1, i);
                break;
            case ComparisonResult::Tie:
                winners.push_back(i);
                break;
            case ComparisonResult::SecondWins:
                break;
            }
        }
        return winners;
    }
}
