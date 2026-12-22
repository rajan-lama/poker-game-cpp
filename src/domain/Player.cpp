#include "poker/domain/Player.hpp"

#include <stdexcept>
#include <utility>

namespace poker::domain
{
    namespace
    {
        using R = common::Result<void, PlayerError>;
    }

    Player::Player(PlayerId id, std::string name, PlayerType type, ChipAmount chipBalance)
        : id_(id), name_(std::move(name)), type_(type), chipBalance_(chipBalance)
    {
        if (name_.empty())
        {
            throw std::invalid_argument("Player: name must not be empty");
        }
    }

    common::Result<void, PlayerError> Player::debitChips(ChipAmount amount)
    {
        if (!isActive())
        {
            return R::failure(PlayerError::NotActive);
        }
        const auto remaining = chipBalance_.trySubtract(amount);
        if (!remaining)
        {
            return R::failure(PlayerError::InsufficientChips);
        }
        chipBalance_ = remaining.value();
        return R::success();
    }

    void Player::creditChips(ChipAmount amount)
    {
        const auto total = chipBalance_.tryAdd(amount);
        if (!total)
        {
            throw std::overflow_error("Player::creditChips: chip balance overflow");
        }
        chipBalance_ = total.value();
    }

    common::Result<void, PlayerError> Player::setHandStatus(HandStatus status)
    {
        const bool allowed = handStatus_ == HandStatus::Active &&
                             (status == HandStatus::Folded || status == HandStatus::AllIn);
        if (!allowed)
        {
            return R::failure(PlayerError::InvalidStatusTransition);
        }
        handStatus_ = status;
        return R::success();
    }

    common::Result<void, PlayerError> Player::setSeatStatus(SeatStatus status)
    {
        bool allowed = false;
        switch (seatStatus_)
        {
        case SeatStatus::Seated:
            allowed = status == SeatStatus::Eliminated || status == SeatStatus::SittingOut;
            break;
        case SeatStatus::SittingOut:
            allowed = status == SeatStatus::Seated;
            break;
        case SeatStatus::Eliminated:
            allowed = false;
            break;
        }
        if (!allowed)
        {
            return R::failure(PlayerError::InvalidStatusTransition);
        }
        seatStatus_ = status;
        return R::success();
    }

    void Player::resetForNewHand()
    {
        hand_.clear();
        handStatus_ = HandStatus::Active;
    }
}
