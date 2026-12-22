#include "poker/domain/ChipAmount.hpp"

#include <limits>
#include <stdexcept>

namespace poker::domain
{
    ChipAmount::ChipAmount(std::int64_t value) : value_(value)
    {
        if (value < 0)
        {
            throw std::invalid_argument("ChipAmount: value must not be negative");
        }
    }

    common::Result<ChipAmount, ChipError> ChipAmount::tryCreate(std::int64_t value)
    {
        using R = common::Result<ChipAmount, ChipError>;
        if (value < 0)
        {
            return R::failure(ChipError::Negative);
        }
        return R::success(ChipAmount(value));
    }

    common::Result<ChipAmount, ChipError> ChipAmount::tryAdd(ChipAmount other) const
    {
        using R = common::Result<ChipAmount, ChipError>;
        if (value_ > std::numeric_limits<std::int64_t>::max() - other.value_)
        {
            return R::failure(ChipError::Overflow);
        }
        return R::success(ChipAmount(value_ + other.value_));
    }

    common::Result<ChipAmount, ChipError> ChipAmount::trySubtract(ChipAmount other) const
    {
        using R = common::Result<ChipAmount, ChipError>;
        if (other.value_ > value_)
        {
            return R::failure(ChipError::Insufficient);
        }
        return R::success(ChipAmount(value_ - other.value_));
    }
}
