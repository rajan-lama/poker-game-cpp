#include "poker/domain/ChipAmount.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

using poker::domain::ChipAmount;
using poker::domain::ChipError;

TEST(ChipAmountTest, DefaultIsZero)
{
    EXPECT_TRUE(ChipAmount().isZero());
    EXPECT_EQ(ChipAmount().value(), 0);
}

TEST(ChipAmountTest, HoldsItsValue)
{
    EXPECT_EQ(ChipAmount(250).value(), 250);
    EXPECT_FALSE(ChipAmount(250).isZero());
}

TEST(ChipAmountTest, NegativeConstructionIsAProgrammerError)
{
    EXPECT_THROW(ChipAmount(-1), std::invalid_argument);
}

TEST(ChipAmountTest, TryCreateAcceptsZeroAndPositive)
{
    EXPECT_EQ(ChipAmount::tryCreate(0).value(), ChipAmount(0));
    EXPECT_EQ(ChipAmount::tryCreate(75).value(), ChipAmount(75));
}

TEST(ChipAmountTest, TryCreateRejectsNegativeWithoutThrowing)
{
    const auto result = ChipAmount::tryCreate(-5);

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), ChipError::Negative);
}

TEST(ChipAmountTest, ComparesByValue)
{
    EXPECT_EQ(ChipAmount(10), ChipAmount(10));
    EXPECT_LT(ChipAmount(10), ChipAmount(11));
    EXPECT_GT(ChipAmount(12), ChipAmount(11));
}

TEST(ChipAmountTest, AddsAmounts)
{
    EXPECT_EQ(ChipAmount(30).tryAdd(ChipAmount(12)).value(), ChipAmount(42));
}

TEST(ChipAmountTest, AddOverflowIsReported)
{
    const ChipAmount max(std::numeric_limits<std::int64_t>::max());

    const auto result = max.tryAdd(ChipAmount(1));

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), ChipError::Overflow);
}

TEST(ChipAmountTest, AddingToMaximumWithZeroIsFine)
{
    const ChipAmount max(std::numeric_limits<std::int64_t>::max());

    EXPECT_EQ(max.tryAdd(ChipAmount()).value(), max);
}

TEST(ChipAmountTest, SubtractsAmounts)
{
    EXPECT_EQ(ChipAmount(30).trySubtract(ChipAmount(12)).value(), ChipAmount(18));
    EXPECT_TRUE(ChipAmount(30).trySubtract(ChipAmount(30)).value().isZero());
}

TEST(ChipAmountTest, SubtractingMoreThanHeldIsReported)
{
    const auto result = ChipAmount(10).trySubtract(ChipAmount(11));

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), ChipError::Insufficient);
}
