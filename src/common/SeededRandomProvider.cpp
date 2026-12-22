#include "poker/common/SeededRandomProvider.hpp"

#include <stdexcept>

namespace poker::common
{
    SeededRandomProvider::SeededRandomProvider(std::uint64_t seed)
        : seed_(seed), engine_(seed)
    {
    }

    SeededRandomProvider SeededRandomProvider::fromRandomDevice()
    {
        std::random_device device;
        const std::uint64_t high = device();
        const std::uint64_t low = device();
        return SeededRandomProvider((high << 32U) | (low & 0xFFFFFFFFULL));
    }

    std::size_t SeededRandomProvider::nextBelow(std::size_t bound)
    {
        if (bound == 0)
        {
            throw std::invalid_argument("SeededRandomProvider::nextBelow: bound must be > 0");
        }

        const auto range = static_cast<std::uint64_t>(bound);

        // Rejection sampling: discard the low values that would make the
        // modulo biased, so every result in [0, bound) is equally likely.
        const std::uint64_t threshold = (0 - range) % range;
        std::uint64_t value = engine_();
        while (value < threshold)
        {
            value = engine_();
        }
        return static_cast<std::size_t>(value % range);
    }
}
