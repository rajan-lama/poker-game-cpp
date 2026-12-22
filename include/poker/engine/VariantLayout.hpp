#pragma once

#include "poker/domain/GameConfig.hpp"

#include <cstddef>
#include <optional>

namespace poker::engine
{
    /// How many cards a variant deals. Plain data for now; it moves into the
    /// variant rules (IGameRules) in Phase 6.
    struct VariantLayout
    {
        std::size_t privateCards;   ///< Per player.
        std::size_t flopCards;
        std::size_t turnCards;
        std::size_t riverCards;
        /// How many private cards a showdown hand must use; empty means any five cards.
        std::optional<std::size_t> exactHoleCards;

        [[nodiscard]] std::size_t communityTotal() const noexcept { return flopCards + turnCards + riverCards; }

        [[nodiscard]] static VariantLayout forVariant(domain::GameVariant variant) noexcept
        {
            switch (variant)
            {
            case domain::GameVariant::TexasHoldem:  return {2, 3, 1, 1, std::nullopt};
            case domain::GameVariant::Omaha:        return {4, 3, 1, 1, std::size_t{2}};
            case domain::GameVariant::FiveCardDraw: return {5, 0, 0, 0, std::nullopt};
            }
            return {0, 0, 0, 0, std::nullopt};
        }
    };
}
