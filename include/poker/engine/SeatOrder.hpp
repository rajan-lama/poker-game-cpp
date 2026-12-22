#pragma once

#include <cstddef>
#include <optional>
#include <vector>

namespace poker::engine
{
    /// One flag per seat, in clockwise order. Meaning depends on the use: "takes
    /// part in this hand", "can currently act", and so on.
    using SeatMask = std::vector<bool>;

    /// The first flagged seat strictly after `from`, moving clockwise and
    /// wrapping. May return `from` itself when it is the only flagged seat
    /// (after a full lap). Returns nullopt when no seat is flagged.
    /// Throws std::out_of_range if `from` is not a valid seat of a non-empty mask.
    [[nodiscard]] std::optional<std::size_t> nextSeatAfter(const SeatMask& mask, std::size_t from);

    [[nodiscard]] std::size_t countSeats(const SeatMask& mask) noexcept;
}
