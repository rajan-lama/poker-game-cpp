#pragma once

#include "poker/common/Result.hpp"
#include "poker/domain/ChipAmount.hpp"
#include "poker/domain/Player.hpp"
#include "poker/evaluation/HandEvaluationResult.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace poker::engine
{
    enum class PotError
    {
        SizeMismatch,   ///< Inputs do not describe the same seats.
        NoContenders,   ///< Every contributor folded: an impossible state.
        MissingHand,    ///< A pot needs a showdown and an eligible seat has no evaluated hand.
        InvalidSeat,
        Imbalance       ///< Payouts do not equal contributions: a bug, never expected.
    };

    /// One pot: its chips and the seats that may win it.
    struct Pot
    {
        domain::ChipAmount amount;
        std::vector<std::size_t> eligibleSeats;   ///< Seat order; never includes a folded seat.
    };

    /// Chips nobody matched, returned to the player who put them in.
    struct UncalledReturn
    {
        std::size_t seat;
        domain::ChipAmount amount;
    };

    struct PotBreakdown
    {
        std::vector<Pot> pots;                   ///< Main pot first, then side pots.
        std::optional<UncalledReturn> uncalled;
    };

    struct PotAward
    {
        std::size_t potIndex;
        std::size_t seat;
        domain::ChipAmount amount;
    };

    struct Settlement
    {
        PotBreakdown breakdown;
        std::vector<PotAward> awards;
        std::vector<domain::ChipAmount> payouts;   ///< Per seat: awards plus any returned uncalled bet.
    };

    /// Turns the contribution ledger into pots and pays them out.
    ///
    /// `calculate` and `settle` are pure. `pay` is the only operation that changes
    /// player stacks, which is why PotManager is a friend of Player (DECISIONS.md D-16).
    class PotManager
    {
    public:
        /// Builds the uncalled-bet return and the main and side pots (GAME_RULES.md §8).
        /// `contributions[seat]` is the seat's total in the hand; `folded[seat]` says
        /// whether the seat gave up its claim. Folded chips stay in the pots.
        [[nodiscard]] static common::Result<PotBreakdown, PotError> calculate(
            std::span<const domain::ChipAmount> contributions, std::span<const bool> folded);

        /// Decides each pot's winners and splits ties. `hands[seat]` must hold an
        /// evaluated hand for every seat eligible for a pot with more than one
        /// eligible seat. Odd chips go to the tied winners from the first seat left
        /// of `dealerSeat`, one each, per pot (DECISIONS.md D-06).
        [[nodiscard]] static common::Result<Settlement, PotError> settle(
            PotBreakdown breakdown, std::span<const std::optional<evaluation::HandEvaluationResult>> hands,
            std::size_t dealerSeat);

        /// Adds each seat's payout to its stack.
        static void pay(std::vector<domain::Player>& players, std::span<const domain::ChipAmount> payouts);
    };
}
