#pragma once

#include "poker/common/Result.hpp"
#include "poker/domain/ChipAmount.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace poker::domain
{
    enum class GameVariant
    {
        TexasHoldem,
        Omaha,
        FiveCardDraw
    };

    enum class BettingStructure
    {
        NoLimit,
        PotLimit,
        FixedLimit
    };

    enum class ConfigError
    {
        InvalidPlayerLimits,
        InvalidStartingChips,
        UnsupportedBettingStructure,
        InvalidBlinds,
        InvalidFixedLimit,
        InvalidDrawLimit
    };

    /// Fixed-Limit parameters (DECISIONS.md D-11).
    struct FixedLimitConfig
    {
        ChipAmount smallBet{10};
        ChipAmount bigBet{20};
        std::size_t maxBetsPerRound = 4;   ///< One bet plus three raises.
        bool capAppliesHeadsUp = false;
    };

    /// All settings for a game. Validate before starting a hand (GAME_RULES.md §11).
    struct GameConfig
    {
        static constexpr std::size_t MIN_PLAYERS = 2;
        static constexpr std::size_t MAX_PLAYERS = 9;
        static constexpr std::size_t MAX_DRAW_CARDS = 5;

        GameVariant variant = GameVariant::TexasHoldem;
        BettingStructure bettingStructure = BettingStructure::NoLimit;

        std::size_t minPlayers = MIN_PLAYERS;
        std::size_t maxPlayers = MAX_PLAYERS;

        ChipAmount startingChips{1000};
        ChipAmount smallBlind{5};
        ChipAmount bigBlind{10};
        ChipAmount ante{0};   ///< Five-Card Draw defaults to an ante of 5 (DECISIONS.md D-23).

        FixedLimitConfig fixedLimit;
        std::size_t maxDrawCards = 3;   ///< Five-Card Draw replacement limit (DECISIONS.md D-12).

        std::optional<std::uint64_t> randomSeed;  ///< Recorded for reproducible games.

        /// Seat (registration order, from 0) that receives the first dealer button.
        /// If that seat cannot play, the next playing seat gets it.
        std::size_t dealerStartingSeat = 0;

        /// Defaults for a variant, using its default betting structure (DECISIONS.md D-03).
        [[nodiscard]] static GameConfig defaultsFor(GameVariant variant);

        /// Reports the first violated rule.
        [[nodiscard]] common::Result<void, ConfigError> validate() const;
    };
}
