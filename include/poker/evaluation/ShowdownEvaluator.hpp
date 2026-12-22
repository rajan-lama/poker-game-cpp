#pragma once

#include "poker/common/Result.hpp"
#include "poker/domain/Card.hpp"
#include "poker/evaluation/HandEvaluationResult.hpp"
#include "poker/evaluation/HandEvaluator.hpp"

#include <cstddef>
#include <optional>
#include <span>

namespace poker::evaluation
{
    /// How many private cards a player must use in a five-card hand.
    ///  - `std::nullopt`: any five of the player's and the board's cards (Texas Hold'em).
    ///  - a number k: exactly k private cards and 5-k board cards (Omaha: 2).
    using ExactHoleCards = std::optional<std::size_t>;

    /// Finds a player's best hand at showdown for a variant's card-use rule.
    /// Builds the legal five-card candidates and lets HandEvaluator rank them.
    class ShowdownEvaluator
    {
    public:
        /// Errors: TooFewCards if the player or board cannot supply the required cards;
        /// DuplicateCard if a card repeats across the cards given.
        [[nodiscard]] static common::Result<HandEvaluationResult, EvaluationError> evaluate(
            std::span<const domain::Card> holeCards, std::span<const domain::Card> board, ExactHoleCards exactHoleCards);
    };
}
