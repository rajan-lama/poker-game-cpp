#include "poker/engine/SeatOrder.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

using namespace poker::engine;

TEST(SeatOrderTest, FindsTheNextFlaggedSeatAfter)
{
    const SeatMask mask{true, false, true, true};

    EXPECT_EQ(nextSeatAfter(mask, 0), 2U);
    EXPECT_EQ(nextSeatAfter(mask, 2), 3U);
}

TEST(SeatOrderTest, WrapsAroundTheTable)
{
    const SeatMask mask{true, false, true, false};

    EXPECT_EQ(nextSeatAfter(mask, 2), 0U);
    EXPECT_EQ(nextSeatAfter(mask, 3), 0U);
}

TEST(SeatOrderTest, StartingSeatIsNotItsOwnSuccessorUnlessAlone)
{
    EXPECT_EQ(nextSeatAfter(SeatMask{true, true, false}, 0), 1U);
    EXPECT_EQ(nextSeatAfter(SeatMask{false, true, false}, 1), 1U);   // full lap
}

TEST(SeatOrderTest, NoFlaggedSeatGivesNothing)
{
    EXPECT_FALSE(nextSeatAfter(SeatMask{false, false, false}, 1).has_value());
    EXPECT_FALSE(nextSeatAfter(SeatMask{}, 0).has_value());
}

TEST(SeatOrderTest, InvalidStartingSeatIsAProgrammerError)
{
    EXPECT_THROW((void)nextSeatAfter(SeatMask{true, true}, 2), std::out_of_range);
}

TEST(SeatOrderTest, CountsFlaggedSeats)
{
    EXPECT_EQ(countSeats(SeatMask{true, false, true, true}), 3U);
    EXPECT_EQ(countSeats(SeatMask{}), 0U);
}
