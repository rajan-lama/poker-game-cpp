#pragma once

#include "poker/domain/ChipAmount.hpp"
#include "poker/domain/GameConfig.hpp"
#include "poker/engine/GamePhase.hpp"
#include "poker/evaluation/ShowdownEvaluator.hpp"

#include <cstddef>
#include <memory>
#include <optional>

namespace poker::rules
{
    /// What happens when a betting round finishes and at least two players remain.
    enum class StreetStep
    {
        DealCommunityCards,   ///< Reveal more board cards, then bet again.
        Draw,                 ///< Players exchange cards (Five-Card Draw).
        Showdown              ///< No more betting: compare hands.
    };

    struct StreetPlan
    {
        StreetStep step;
        std::size_t communityCards = 0;   ///< Only for DealCommunityCards.
    };

    /// The parts of a hand that differ between poker variants, and nothing else. The GameEngine
    /// owns the lifecycle (dealing, betting, settlement) and asks the rules only these questions
    /// (DECISIONS.md D-22). Betting arithmetic, pots, and hand ranking are not variant rules.
    class IGameRules
    {
    public:
        virtual ~IGameRules() = default;

        [[nodiscard]] virtual domain::GameVariant variant() const noexcept = 0;

        /// Private cards dealt to each player.
        [[nodiscard]] virtual std::size_t privateCardCount() const noexcept = 0;

        /// True if the first round is opened by a small and big blind; otherwise only antes are posted.
        [[nodiscard]] virtual bool usesBlinds() const noexcept = 0;

        /// The phase of the first betting round.
        [[nodiscard]] virtual engine::GamePhase firstBettingPhase() const noexcept = 0;

        /// What follows the given betting phase. Empty if it is not a betting phase of this variant.
        [[nodiscard]] virtual std::optional<StreetPlan> planAfter(engine::GamePhase bettingPhase) const noexcept = 0;

        /// The Fixed-Limit bet size of a betting phase (small early, big late).
        [[nodiscard]] virtual domain::ChipAmount fixedBetSize(engine::GamePhase bettingPhase,
                                                              const domain::FixedLimitConfig& limits) const noexcept = 0;

        /// How many private cards a showdown hand must use; empty means any five cards.
        [[nodiscard]] virtual evaluation::ExactHoleCards showdownHoleCards() const noexcept = 0;
    };

    /// The rules for a variant. Never null for a supported variant.
    [[nodiscard]] std::unique_ptr<const IGameRules> makeRules(domain::GameVariant variant);
}
