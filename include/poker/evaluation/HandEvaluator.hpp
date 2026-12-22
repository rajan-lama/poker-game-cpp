#pragma once

#include "poker/common/Result.hpp"
#include "poker/domain/Card.hpp"
#include "poker/evaluation/HandEvaluationResult.hpp"

#include <array>
#include <span>

namespace poker::evaluation
{
    enum class EvaluationError
    {
        TooFewCards,    ///< Fewer than five cards were supplied.
        DuplicateCard,  ///< The same card appears twice: an invalid game state.
        NoCandidates    ///< The candidate list was empty.
    };

    /// Stateless poker hand evaluator. It ranks five-card combinations and finds
    /// the best hand within a set of cards. It does not know which cards a
    /// variant allows: the variant rules supply the legal combinations
    /// (DECISIONS.md D-15).
    class HandEvaluator
    {
    public:
        /// Ranks exactly five cards. Throws std::invalid_argument if a card is
        /// repeated (a programmer error; use bestOf for untrusted input).
        [[nodiscard]] static HandEvaluationResult evaluate(const std::array<domain::Card, 5>& cards);

        /// The best five-card hand from any five of `cards` (Texas Hold'em: pass
        /// the player's cards plus the board). Needs at least five distinct cards.
        [[nodiscard]] static common::Result<HandEvaluationResult, EvaluationError> bestOf(
            std::span<const domain::Card> cards);

        /// The best hand among explicit five-card candidates (Omaha: the variant
        /// rules generate the legal 2+3 combinations and pass them here).
        [[nodiscard]] static common::Result<HandEvaluationResult, EvaluationError> bestOfCandidates(
            std::span<const std::array<domain::Card, 5>> candidates);
    };
}
