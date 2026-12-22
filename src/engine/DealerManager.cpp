#include "poker/engine/DealerManager.hpp"

namespace poker::engine
{
    namespace
    {
        constexpr std::size_t MIN_PARTICIPANTS = 2;
    }

    common::Result<std::size_t, PositionError> DealerManager::assignDealer(const SeatMask& participating,
                                                                           std::size_t startingSeat)
    {
        using R = common::Result<std::size_t, PositionError>;
        if (!maskFits(participating) || startingSeat >= seatCount_)
        {
            return R::failure(PositionError::InvalidSeat);
        }
        if (countSeats(participating) < MIN_PARTICIPANTS)
        {
            return R::failure(PositionError::NotEnoughPlayers);
        }

        const std::size_t seat = participating[startingSeat] ? startingSeat
                                                             : *nextSeatAfter(participating, startingSeat);
        dealer_ = seat;
        return R::success(seat);
    }

    common::Result<std::size_t, PositionError> DealerManager::rotateDealer(const SeatMask& participating)
    {
        using R = common::Result<std::size_t, PositionError>;
        if (!dealer_)
        {
            return R::failure(PositionError::NoDealerAssigned);
        }
        if (!maskFits(participating))
        {
            return R::failure(PositionError::InvalidSeat);
        }
        if (countSeats(participating) < MIN_PARTICIPANTS)
        {
            return R::failure(PositionError::NotEnoughPlayers);
        }

        dealer_ = *nextSeatAfter(participating, *dealer_);
        return R::success(*dealer_);
    }

    common::Result<BlindPositions, PositionError> DealerManager::blindPositions(
        const SeatMask& participating) const
    {
        using R = common::Result<BlindPositions, PositionError>;
        if (!dealer_)
        {
            return R::failure(PositionError::NoDealerAssigned);
        }
        if (!maskFits(participating))
        {
            return R::failure(PositionError::InvalidSeat);
        }
        const std::size_t count = countSeats(participating);
        if (count < MIN_PARTICIPANTS)
        {
            return R::failure(PositionError::NotEnoughPlayers);
        }

        if (count == MIN_PARTICIPANTS)
        {
            if (!participating[*dealer_])
            {
                return R::failure(PositionError::InvalidSeat);
            }
            return R::success(BlindPositions{*dealer_, *dealer_, *nextSeatAfter(participating, *dealer_)});
        }

        const std::size_t smallBlind = *nextSeatAfter(participating, *dealer_);
        const std::size_t bigBlind = *nextSeatAfter(participating, smallBlind);
        return R::success(BlindPositions{*dealer_, smallBlind, bigBlind});
    }
}
