#pragma once

#include "poker/rules/IGameRules.hpp"

namespace poker::rules
{
    /// Five-Card Draw: five private cards, antes instead of blinds, a betting round, a draw,
    /// and a second betting round. No community cards (GAME_RULES.md §5).
    class FiveCardDrawRules final : public IGameRules
    {
    public:
        [[nodiscard]] domain::GameVariant variant() const noexcept override { return domain::GameVariant::FiveCardDraw; }
        [[nodiscard]] std::size_t privateCardCount() const noexcept override { return 5; }
        [[nodiscard]] bool usesBlinds() const noexcept override { return false; }
        [[nodiscard]] engine::GamePhase firstBettingPhase() const noexcept override
        {
            return engine::GamePhase::FirstBettingRound;
        }
        [[nodiscard]] std::optional<StreetPlan> planAfter(engine::GamePhase bettingPhase) const noexcept override;
        [[nodiscard]] domain::ChipAmount fixedBetSize(engine::GamePhase bettingPhase,
                                                      const domain::FixedLimitConfig& limits) const noexcept override;
        [[nodiscard]] evaluation::ExactHoleCards showdownHoleCards() const noexcept override { return std::nullopt; }
    };
}
