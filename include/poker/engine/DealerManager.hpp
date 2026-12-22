#pragma once

#include "poker/common/Result.hpp"
#include "poker/engine/SeatOrder.hpp"

#include <cstddef>
#include <optional>

namespace poker::engine
{
    enum class PositionError
    {
        NotEnoughPlayers,   ///< Fewer than two seats take part.
        InvalidSeat,        ///< A seat index or mask size does not fit the table.
        NoDealerAssigned    ///< The button has not been placed yet.
    };

    struct BlindPositions
    {
        std::size_t dealer;
        std::size_t smallBlind;
        std::size_t bigBlind;
    };

    /// Tracks the dealer button and derives blind positions. Pure position
    /// logic: it knows nothing about cards, chips, or players.
    ///
    /// Moving button (DECISIONS.md D-07): the button always advances to the next
    /// seat that takes part in the hand. Heads-up, the button is the small blind
    /// (D-17).
    class DealerManager
    {
    public:
        explicit DealerManager(std::size_t seatCount) noexcept : seatCount_(seatCount) {}

        /// Places the button on `startingSeat`, or the next participating seat after it.
        [[nodiscard]] common::Result<std::size_t, PositionError> assignDealer(const SeatMask& participating,
                                                                              std::size_t startingSeat);

        /// Moves the button to the next participating seat after the current one.
        /// Works even if the current button holder no longer participates.
        [[nodiscard]] common::Result<std::size_t, PositionError> rotateDealer(const SeatMask& participating);

        [[nodiscard]] std::optional<std::size_t> dealer() const noexcept { return dealer_; }

        /// Heads-up (exactly two participants): the dealer is the small blind and
        /// the other player is the big blind. Otherwise the small blind is the
        /// next participant after the dealer and the big blind the one after that.
        [[nodiscard]] common::Result<BlindPositions, PositionError> blindPositions(
            const SeatMask& participating) const;

    private:
        [[nodiscard]] bool maskFits(const SeatMask& participating) const noexcept
        {
            return participating.size() == seatCount_;
        }

        std::size_t seatCount_;
        std::optional<std::size_t> dealer_;
    };
}
