#pragma once

#include "poker/engine/DealerManager.hpp"
#include "poker/engine/SeatOrder.hpp"

#include <cstddef>
#include <optional>

namespace poker::engine
{
    /// Decides who acts next. Pure order logic over a mask of seats that can
    /// currently act (seated, not folded, not all-in). Folded and all-in players
    /// are therefore never chosen. Whether a betting round is complete depends on
    /// the bets and is decided by the BettingEngine, not here.
    class TurnManager
    {
    public:
        /// Pre-flop: the first able seat after the big blind. Heads-up this is the
        /// dealer (small blind), who acts first.
        [[nodiscard]] static std::optional<std::size_t> firstToActPreFlop(const SeatMask& canAct,
                                                                          const BlindPositions& positions);

        /// After the flop: the first able seat after the dealer. Heads-up this is the
        /// big blind, so the dealer acts last.
        [[nodiscard]] static std::optional<std::size_t> firstToActPostFlop(const SeatMask& canAct,
                                                                           std::size_t dealer);

        /// The next able seat strictly after `current`.
        [[nodiscard]] static std::optional<std::size_t> nextToAct(const SeatMask& canAct, std::size_t current);
    };
}
