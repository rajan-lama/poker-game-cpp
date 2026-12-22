#include "poker/engine/SeatOrder.hpp"

#include <algorithm>
#include <stdexcept>

namespace poker::engine
{
    std::optional<std::size_t> nextSeatAfter(const SeatMask& mask, std::size_t from)
    {
        if (mask.empty())
        {
            return std::nullopt;
        }
        if (from >= mask.size())
        {
            throw std::out_of_range("nextSeatAfter: seat out of range");
        }
        for (std::size_t step = 1; step <= mask.size(); ++step)
        {
            const std::size_t seat = (from + step) % mask.size();
            if (mask[seat])
            {
                return seat;
            }
        }
        return std::nullopt;
    }

    std::size_t countSeats(const SeatMask& mask) noexcept
    {
        return static_cast<std::size_t>(std::count(mask.begin(), mask.end(), true));
    }
}
