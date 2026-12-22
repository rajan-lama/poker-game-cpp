#pragma once

#include <cstddef>

namespace poker::common
{
    /// Source of randomness injected into components that shuffle (DECISIONS.md D-14).
    ///
    /// Deliberately minimal and independent of domain types. Components such as
    /// Deck implement the shuffle algorithm themselves on top of nextBelow(), so
    /// a recorded seed reproduces the same result on any standard library.
    class IRandomProvider
    {
    public:
        virtual ~IRandomProvider() = default;

        /// Returns a uniformly distributed value in [0, bound).
        /// Precondition: bound > 0 (throws std::invalid_argument otherwise).
        [[nodiscard]] virtual std::size_t nextBelow(std::size_t bound) = 0;
    };
}
