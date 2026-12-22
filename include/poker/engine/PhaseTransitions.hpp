#pragma once

#include "poker/domain/GameConfig.hpp"
#include "poker/engine/GamePhase.hpp"

#include <optional>
#include <span>

namespace poker::engine
{
    /// The phase transition table per variant (DECISIONS.md D-15).
    ///
    ///   Hold'em / Omaha : Starting, Dealing, PreFlop, Flop, Turn, River, Showdown, Settlement, Completed
    ///   Five-Card Draw  : Starting, Dealing, FirstBettingRound, Draw, SecondBettingRound, Showdown, Settlement, Completed
    ///
    /// Besides moving to the next phase, two other moves are legal: any betting
    /// phase may jump to Settlement (everyone but one player folded, so no
    /// showdown), and a completed hand or a waiting game may start a hand.
    class PhaseTransitions
    {
    public:
        /// The normal order of phases for one hand, from Starting to Completed.
        [[nodiscard]] static std::span<const GamePhase> sequence(domain::GameVariant variant) noexcept;

        /// The next phase in the normal order. Waiting and Completed lead to Starting.
        /// Returns nullopt if `current` does not occur in the variant's phases.
        [[nodiscard]] static std::optional<GamePhase> nextPhase(domain::GameVariant variant, GamePhase current) noexcept;

        [[nodiscard]] static bool isBettingPhase(GamePhase phase) noexcept;

        [[nodiscard]] static bool isValidTransition(domain::GameVariant variant, GamePhase from, GamePhase to) noexcept;
    };
}
