#include "poker/evaluation/ShowdownEvaluator.hpp"

#include <algorithm>
#include <array>
#include <vector>

namespace poker::evaluation
{
    using domain::Card;

    namespace
    {
        /// Appends every k-element subset of [0, n) to `out`, each in increasing order.
        void subsets(std::size_t n, std::size_t k, std::vector<std::vector<std::size_t>>& out)
        {
            std::vector<std::size_t> current;
            auto recurse = [&](auto&& self, std::size_t start) -> void
            {
                if (current.size() == k)
                {
                    out.push_back(current);
                    return;
                }
                for (std::size_t i = start; i < n; ++i)
                {
                    current.push_back(i);
                    self(self, i + 1);
                    current.pop_back();
                }
            };
            recurse(recurse, 0);
        }
    }

    common::Result<HandEvaluationResult, EvaluationError> ShowdownEvaluator::evaluate(
        std::span<const Card> holeCards, std::span<const Card> board, ExactHoleCards exactHoleCards)
    {
        using R = common::Result<HandEvaluationResult, EvaluationError>;

        std::vector<Card> all(holeCards.begin(), holeCards.end());
        all.insert(all.end(), board.begin(), board.end());
        if (!exactHoleCards)
        {
            return HandEvaluator::bestOf(all);
        }

        const std::size_t fromHole = *exactHoleCards;
        if (fromHole > 5 || holeCards.size() < fromHole || board.size() < 5 - fromHole)
        {
            return R::failure(EvaluationError::TooFewCards);
        }
        // bestOf also detects duplicates across hole and board; run it as a validity check.
        if (const auto valid = HandEvaluator::bestOf(all); !valid && valid.error() == EvaluationError::DuplicateCard)
        {
            return R::failure(EvaluationError::DuplicateCard);
        }

        std::vector<std::vector<std::size_t>> holeChoices;
        std::vector<std::vector<std::size_t>> boardChoices;
        subsets(holeCards.size(), fromHole, holeChoices);
        subsets(board.size(), 5 - fromHole, boardChoices);

        std::vector<std::array<Card, 5>> candidates;
        candidates.reserve(holeChoices.size() * boardChoices.size());
        for (const auto& h : holeChoices)
        {
            for (const auto& b : boardChoices)
            {
                std::vector<Card> picked;
                for (const std::size_t i : h) { picked.push_back(holeCards[i]); }
                for (const std::size_t i : b) { picked.push_back(board[i]); }
                std::array<Card, 5> five{picked[0], picked[1], picked[2], picked[3], picked[4]};
                candidates.push_back(five);
            }
        }
        return HandEvaluator::bestOfCandidates(candidates);
    }
}
