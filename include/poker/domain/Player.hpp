#pragma once

#include "poker/common/Result.hpp"
#include "poker/domain/ChipAmount.hpp"
#include "poker/domain/Hand.hpp"
#include "poker/domain/PlayerId.hpp"

#include <string>

namespace poker::engine
{
    // Forward declarations only: Player names the components allowed to mutate
    // it without depending on any engine header (DECISIONS.md D-16).
    class GameEngine;
    class BettingEngine;
    class PotManager;
}

namespace poker::domain
{
    enum class PlayerType
    {
        Human,
        AI
    };

    /// Status within the current hand. Reset at the start of every hand.
    enum class HandStatus
    {
        Active,
        Folded,
        AllIn
    };

    /// Status at the table. Persists across hands (freezeout, DECISIONS.md D-07).
    enum class SeatStatus
    {
        Seated,
        Eliminated,
        SittingOut
    };

    enum class PlayerError
    {
        InsufficientChips,
        NotActive,
        InvalidStatusTransition
    };

    struct PlayerTestAccess; // defined in the test fixtures only

    /// A poker participant: identity, stack, cards, and status.
    ///
    /// Player has no public mutators. Per-hand contributions are tracked by the
    /// betting/pot ledger, not here (DECISIONS.md D-16). A Player never decides
    /// whether a betting action is legal.
    class Player
    {
    public:
        /// Throws std::invalid_argument if `name` is empty.
        Player(PlayerId id, std::string name, PlayerType type, ChipAmount chipBalance);

        [[nodiscard]] PlayerId getId() const noexcept { return id_; }
        [[nodiscard]] const std::string& getName() const noexcept { return name_; }
        [[nodiscard]] PlayerType getType() const noexcept { return type_; }
        [[nodiscard]] ChipAmount getChipBalance() const noexcept { return chipBalance_; }
        [[nodiscard]] const Hand& getHand() const noexcept { return hand_; }
        [[nodiscard]] HandStatus getHandStatus() const noexcept { return handStatus_; }
        [[nodiscard]] SeatStatus getSeatStatus() const noexcept { return seatStatus_; }

        /// Seated and still able to act in the current hand.
        [[nodiscard]] bool isActive() const noexcept
        {
            return seatStatus_ == SeatStatus::Seated && handStatus_ == HandStatus::Active;
        }
        [[nodiscard]] bool isAllIn() const noexcept { return handStatus_ == HandStatus::AllIn; }
        [[nodiscard]] bool isFolded() const noexcept { return handStatus_ == HandStatus::Folded; }

    private:
        friend class engine::GameEngine;
        friend class engine::BettingEngine;
        friend class engine::PotManager;
        friend struct PlayerTestAccess;

        /// Only an Active, seated player may commit chips; the amount may not
        /// exceed the balance. State is unchanged on failure.
        [[nodiscard]] common::Result<void, PlayerError> debitChips(ChipAmount amount);

        /// Throws std::overflow_error if the balance would overflow (an impossible state).
        void creditChips(ChipAmount amount);

        /// Allowed: Active -> Folded, Active -> AllIn. Anything else fails.
        [[nodiscard]] common::Result<void, PlayerError> setHandStatus(HandStatus status);

        /// Allowed: Seated <-> SittingOut, Seated -> Eliminated. Eliminated is final.
        [[nodiscard]] common::Result<void, PlayerError> setSeatStatus(SeatStatus status);

        [[nodiscard]] Hand& mutableHand() noexcept { return hand_; }

        /// Clears the cards and makes the player Active for the next hand.
        void resetForNewHand();

        PlayerId id_;
        std::string name_;
        PlayerType type_;
        ChipAmount chipBalance_;
        Hand hand_;
        HandStatus handStatus_ = HandStatus::Active;
        SeatStatus seatStatus_ = SeatStatus::Seated;
    };
}
