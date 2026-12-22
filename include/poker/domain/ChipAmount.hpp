#pragma once

#include "poker/common/Result.hpp"

#include <cstdint>

namespace poker::domain
{
    enum class ChipError
    {
        Negative,     ///< A negative amount was requested.
        Overflow,     ///< The result would exceed the maximum supported amount.
        Insufficient  ///< Subtraction would go below zero.
    };

    /// A non-negative whole number of chips. Chip accounting is integer-only;
    /// floating point is never used. The smallest denomination is 1 chip and the
    /// largest supported amount is the maximum of std::int64_t.
    class ChipAmount
    {
    public:
        /// Zero chips.
        constexpr ChipAmount() noexcept = default;

        /// Throws std::invalid_argument if `value` is negative. Use tryCreate()
        /// for values that come from user input.
        explicit ChipAmount(std::int64_t value);

        [[nodiscard]] static common::Result<ChipAmount, ChipError> tryCreate(std::int64_t value);

        [[nodiscard]] constexpr std::int64_t value() const noexcept { return value_; }
        [[nodiscard]] constexpr bool isZero() const noexcept { return value_ == 0; }

        [[nodiscard]] common::Result<ChipAmount, ChipError> tryAdd(ChipAmount other) const;
        [[nodiscard]] common::Result<ChipAmount, ChipError> trySubtract(ChipAmount other) const;

        friend constexpr auto operator<=>(const ChipAmount&, const ChipAmount&) = default;

    private:
        std::int64_t value_ = 0;
    };
}
