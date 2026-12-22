#pragma once

#include "poker/rules/IGameRules.hpp"

namespace poker::rules
{
    /// Texas Hold'em and Omaha. They share one shape (blinds, then flop, turn and river) and differ
    /// only in the number of private cards and in how many of them a showdown hand must use, so one
    /// class takes those as parameters instead of two near-identical subclasses.
    class CommunityCardRules final : public IGameRules
    {
    public:
        [[nodiscard]] static CommunityCardRules texasHoldem() noexcept;
        [[nodiscard]] static CommunityCardRules omaha() noexcept;

        [[nodiscard]] domain::GameVariant variant() const noexcept override { return variant_; }
        [[nodiscard]] std::size_t privateCardCount() const noexcept override { return privateCards_; }
        [[nodiscard]] bool usesBlinds() const noexcept override { return true; }
        [[nodiscard]] engine::GamePhase firstBettingPhase() const noexcept override { return engine::GamePhase::PreFlop; }
        [[nodiscard]] std::optional<StreetPlan> planAfter(engine::GamePhase bettingPhase) const noexcept override;
        [[nodiscard]] domain::ChipAmount fixedBetSize(engine::GamePhase bettingPhase,
                                                      const domain::FixedLimitConfig& limits) const noexcept override;
        [[nodiscard]] evaluation::ExactHoleCards showdownHoleCards() const noexcept override { return exactHoleCards_; }

    private:
        CommunityCardRules(domain::GameVariant variant, std::size_t privateCards,
                           evaluation::ExactHoleCards exactHoleCards) noexcept
            : variant_(variant), privateCards_(privateCards), exactHoleCards_(exactHoleCards)
        {
        }

        domain::GameVariant variant_;
        std::size_t privateCards_;
        evaluation::ExactHoleCards exactHoleCards_;
    };
}
