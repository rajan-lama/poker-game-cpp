#pragma once

#include "poker/common/IRandomProvider.hpp"

#include <cstdint>
#include <random>

namespace poker::common
{
    /// Deterministic provider backed by std::mt19937_64, whose output sequence is
    /// fully specified by the C++ standard. Bounded values are produced with
    /// rejection sampling implemented here (not std::uniform_int_distribution,
    /// whose results differ between standard libraries), so a seed is portable.
    ///
    /// Record seed() to reproduce a game or a failing simulation.
    class SeededRandomProvider final : public IRandomProvider
    {
    public:
        explicit SeededRandomProvider(std::uint64_t seed);

        /// Creates a provider seeded from std::random_device.
        [[nodiscard]] static SeededRandomProvider fromRandomDevice();

        [[nodiscard]] std::uint64_t seed() const noexcept { return seed_; }

        [[nodiscard]] std::size_t nextBelow(std::size_t bound) override;

    private:
        std::uint64_t seed_;
        std::mt19937_64 engine_;
    };
}
