#include "poker/engine/TurnManager.hpp"

namespace poker::engine
{
    std::optional<std::size_t> TurnManager::firstToActPreFlop(const SeatMask& canAct,
                                                              const BlindPositions& positions)
    {
        return nextSeatAfter(canAct, positions.bigBlind);
    }

    std::optional<std::size_t> TurnManager::firstToActPostFlop(const SeatMask& canAct, std::size_t dealer)
    {
        return nextSeatAfter(canAct, dealer);
    }

    std::optional<std::size_t> TurnManager::nextToAct(const SeatMask& canAct, std::size_t current)
    {
        return nextSeatAfter(canAct, current);
    }
}
