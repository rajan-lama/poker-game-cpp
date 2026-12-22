#include "poker/evaluation/HandEvaluator.hpp"

#include "poker/evaluation/HandComparator.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>

namespace poker::evaluation
{
    using domain::Card;
    using domain::Rank;

    namespace
    {
        using BestResult = common::Result<HandEvaluationResult, EvaluationError>;

        constexpr int ACE = static_cast<int>(Rank::Ace);
        constexpr int FIVE = static_cast<int>(Rank::Five);
        constexpr int TWO = static_cast<int>(Rank::Two);

        struct Group
        {
            int count = 0;
            int rank = 0;
        };

        int rankValue(const Card& card) noexcept { return static_cast<int>(card.getRank()); }

        bool hasDuplicates(std::span<const Card> cards) noexcept
        {
            for (std::size_t i = 0; i < cards.size(); ++i)
            {
                for (std::size_t j = i + 1; j < cards.size(); ++j)
                {
                    if (cards[i] == cards[j])
                    {
                        return true;
                    }
                }
            }
            return false;
        }
    }

    HandEvaluationResult HandEvaluator::evaluate(const std::array<Card, 5>& cards)
    {
        if (hasDuplicates(cards))
        {
            throw std::invalid_argument("HandEvaluator::evaluate: duplicate card");
        }

        std::array<int, ACE + 1> counts{};
        for (const Card& card : cards)
        {
            ++counts[static_cast<std::size_t>(rankValue(card))];
        }

        // Groups of equal ranks, ordered by count then rank (both descending).
        std::array<Group, 5> groups{};
        std::size_t groupCount = 0;
        for (int rank = ACE; rank >= TWO; --rank)
        {
            const int count = counts[static_cast<std::size_t>(rank)];
            if (count > 0)
            {
                groups[groupCount++] = Group{count, rank};
            }
        }
        std::stable_sort(groups.begin(), groups.begin() + static_cast<std::ptrdiff_t>(groupCount),
                         [](const Group& a, const Group& b) { return a.count > b.count; });

        const bool flush = std::all_of(cards.begin(), cards.end(), [&](const Card& card) {
            return card.getSuit() == cards[0].getSuit();
        });

        // Straight: five distinct ranks that are consecutive, or the Ace-low
        // wheel A-2-3-4-5 (five-high). Ace never wraps (Q-K-A-2-3 is not a straight).
        int straightHigh = 0;
        if (groupCount == 5)
        {
            if (groups[0].rank - groups[4].rank == 4)
            {
                straightHigh = groups[0].rank;
            }
            else if (groups[0].rank == ACE && groups[1].rank == FIVE && groups[4].rank == TWO)
            {
                straightHigh = FIVE;
            }
        }
        const bool straight = straightHigh != 0;
        const bool wheel = straight && straightHigh == FIVE;

        HandCategory category = HandCategory::HighCard;
        if (straight && flush)
        {
            category = HandCategory::StraightFlush;
        }
        else if (groups[0].count == 4)
        {
            category = HandCategory::FourOfAKind;
        }
        else if (groups[0].count == 3 && groups[1].count == 2)
        {
            category = HandCategory::FullHouse;
        }
        else if (flush)
        {
            category = HandCategory::Flush;
        }
        else if (straight)
        {
            category = HandCategory::Straight;
        }
        else if (groups[0].count == 3)
        {
            category = HandCategory::ThreeOfAKind;
        }
        else if (groups[0].count == 2 && groups[1].count == 2)
        {
            category = HandCategory::TwoPair;
        }
        else if (groups[0].count == 2)
        {
            category = HandCategory::OnePair;
        }

        std::array<Rank, 5> ranks{};
        std::size_t rankCount = 0;
        if (straight)
        {
            ranks[rankCount++] = static_cast<Rank>(straightHigh);
        }
        else
        {
            for (std::size_t i = 0; i < groupCount; ++i)
            {
                ranks[rankCount++] = static_cast<Rank>(groups[i].rank);
            }
        }

        // Order the cards by significance; in a wheel the Ace counts as low.
        std::array<Card, 5> selected = cards;
        const auto sortKey = [&](const Card& card) {
            const int rank = rankValue(card);
            return (wheel && rank == ACE) ? 1 : rank;
        };
        std::sort(selected.begin(), selected.end(), [&](const Card& a, const Card& b) {
            const int countA = counts[static_cast<std::size_t>(rankValue(a))];
            const int countB = counts[static_cast<std::size_t>(rankValue(b))];
            if (countA != countB) { return countA > countB; }
            if (sortKey(a) != sortKey(b)) { return sortKey(a) > sortKey(b); }
            return a.getSuit() < b.getSuit();
        });

        return HandEvaluationResult(category, std::span<const Rank>(ranks.data(), rankCount), selected);
    }

    common::Result<HandEvaluationResult, EvaluationError> HandEvaluator::bestOf(std::span<const Card> cards)
    {
        const std::size_t n = cards.size();
        if (n < 5)
        {
            return BestResult::failure(EvaluationError::TooFewCards);
        }
        if (hasDuplicates(cards))
        {
            return BestResult::failure(EvaluationError::DuplicateCard);
        }

        std::array<std::size_t, 5> index{0, 1, 2, 3, 4};
        std::optional<HandEvaluationResult> best;
        while (true)
        {
            const std::array<Card, 5> combination{cards[index[0]], cards[index[1]], cards[index[2]],
                                                  cards[index[3]], cards[index[4]]};
            HandEvaluationResult current = evaluate(combination);
            if (!best || HandComparator::compare(current, *best) == ComparisonResult::FirstWins)
            {
                best = std::move(current);
            }

            // Advance to the next 5-element combination in lexicographic order.
            std::size_t i = 5;
            while (i > 0 && index[i - 1] == n - 5 + (i - 1))
            {
                --i;
            }
            if (i == 0)
            {
                break;
            }
            ++index[i - 1];
            for (std::size_t j = i; j < 5; ++j)
            {
                index[j] = index[j - 1] + 1;
            }
        }
        return BestResult::success(std::move(*best));
    }

    common::Result<HandEvaluationResult, EvaluationError> HandEvaluator::bestOfCandidates(
        std::span<const std::array<Card, 5>> candidates)
    {
        if (candidates.empty())
        {
            return BestResult::failure(EvaluationError::NoCandidates);
        }

        std::optional<HandEvaluationResult> best;
        for (const auto& candidate : candidates)
        {
            if (hasDuplicates(candidate))
            {
                return BestResult::failure(EvaluationError::DuplicateCard);
            }
            HandEvaluationResult current = evaluate(candidate);
            if (!best || HandComparator::compare(current, *best) == ComparisonResult::FirstWins)
            {
                best = std::move(current);
            }
        }
        return BestResult::success(std::move(*best));
    }
}
