#include "poker/engine/DealerManager.hpp"

#include <gtest/gtest.h>

#include <string>

using namespace poker::engine;

namespace
{
    SeatMask mask(const std::string& flags)
    {
        SeatMask out;
        for (const char c : flags) { out.push_back(c == '1'); }
        return out;
    }
}

TEST(DealerManagerTest, NewManagerHasNoDealer)
{
    EXPECT_FALSE(DealerManager(4).dealer().has_value());
}

TEST(DealerManagerTest, AssignsTheStartingSeatWhenItParticipates)
{
    DealerManager manager(4);

    EXPECT_EQ(manager.assignDealer(mask("1111"), 2).value(), 2U);
    EXPECT_EQ(manager.dealer(), 2U);
}

TEST(DealerManagerTest, AssignsTheNextParticipantWhenStartingSeatSitsOut)
{
    DealerManager manager(4);

    EXPECT_EQ(manager.assignDealer(mask("1001"), 1).value(), 3U);
}

TEST(DealerManagerTest, AssignmentWrapsAround)
{
    DealerManager manager(4);

    EXPECT_EQ(manager.assignDealer(mask("0110"), 3).value(), 1U);
}

TEST(DealerManagerTest, AssignmentRejectsBadInput)
{
    DealerManager manager(4);

    EXPECT_EQ(manager.assignDealer(mask("1111"), 4).error(), PositionError::InvalidSeat);
    EXPECT_EQ(manager.assignDealer(mask("111"), 0).error(), PositionError::InvalidSeat);
    EXPECT_EQ(manager.assignDealer(mask("0100"), 0).error(), PositionError::NotEnoughPlayers);
    EXPECT_FALSE(manager.dealer().has_value());
}

TEST(DealerManagerTest, RotationMovesToTheNextParticipant)
{
    DealerManager manager(4);
    ASSERT_TRUE(manager.assignDealer(mask("1111"), 0));

    EXPECT_EQ(manager.rotateDealer(mask("1111")).value(), 1U);
    EXPECT_EQ(manager.rotateDealer(mask("1111")).value(), 2U);
}

TEST(DealerManagerTest, RotationSkipsSeatsThatDoNotParticipate)
{
    DealerManager manager(5);
    ASSERT_TRUE(manager.assignDealer(mask("11111"), 0));

    EXPECT_EQ(manager.rotateDealer(mask("10011")).value(), 3U);
    EXPECT_EQ(manager.rotateDealer(mask("10011")).value(), 4U);
    EXPECT_EQ(manager.rotateDealer(mask("10011")).value(), 0U);
}

TEST(DealerManagerTest, ButtonMovesOnWhenItsHolderIsEliminated)
{
    DealerManager manager(4);
    ASSERT_TRUE(manager.assignDealer(mask("1111"), 1));

    // Seat 1 held the button and is now out; the button goes to the next survivor.
    EXPECT_EQ(manager.rotateDealer(mask("1011")).value(), 2U);
}

TEST(DealerManagerTest, ButtonVisitsEveryParticipantInOrder)
{
    DealerManager manager(9);
    ASSERT_TRUE(manager.assignDealer(mask("111111111"), 0));

    for (std::size_t expected = 1; expected <= 9; ++expected)
    {
        EXPECT_EQ(manager.rotateDealer(mask("111111111")).value(), expected % 9);
    }
}

TEST(DealerManagerTest, RotationNeedsAnAssignedDealerAndEnoughPlayers)
{
    DealerManager manager(4);
    EXPECT_EQ(manager.rotateDealer(mask("1111")).error(), PositionError::NoDealerAssigned);

    ASSERT_TRUE(manager.assignDealer(mask("1111"), 0));
    EXPECT_EQ(manager.rotateDealer(mask("0100")).error(), PositionError::NotEnoughPlayers);
    EXPECT_EQ(manager.rotateDealer(mask("11")).error(), PositionError::InvalidSeat);
    EXPECT_EQ(manager.dealer(), 0U);   // unchanged after failures
}

TEST(DealerManagerTest, ThreeOrMorePlayersPostBlindsLeftOfTheDealer)
{
    DealerManager manager(6);
    ASSERT_TRUE(manager.assignDealer(mask("111111"), 2));

    const auto blinds = manager.blindPositions(mask("111111")).value();

    EXPECT_EQ(blinds.dealer, 2U);
    EXPECT_EQ(blinds.smallBlind, 3U);
    EXPECT_EQ(blinds.bigBlind, 4U);
}

TEST(DealerManagerTest, BlindsWrapAroundTheTable)
{
    DealerManager manager(4);
    ASSERT_TRUE(manager.assignDealer(mask("1111"), 3));

    const auto blinds = manager.blindPositions(mask("1111")).value();

    EXPECT_EQ(blinds.smallBlind, 0U);
    EXPECT_EQ(blinds.bigBlind, 1U);
}

TEST(DealerManagerTest, BlindsSkipSeatsThatDoNotParticipate)
{
    DealerManager manager(6);
    ASSERT_TRUE(manager.assignDealer(mask("110101"), 0));

    const auto blinds = manager.blindPositions(mask("110101")).value();

    EXPECT_EQ(blinds.dealer, 0U);
    EXPECT_EQ(blinds.smallBlind, 1U);
    EXPECT_EQ(blinds.bigBlind, 3U);
}

TEST(DealerManagerTest, HeadsUpTheDealerIsTheSmallBlind)
{
    DealerManager manager(5);
    ASSERT_TRUE(manager.assignDealer(mask("01010"), 1));

    const auto blinds = manager.blindPositions(mask("01010")).value();

    EXPECT_EQ(blinds.dealer, 1U);
    EXPECT_EQ(blinds.smallBlind, 1U);
    EXPECT_EQ(blinds.bigBlind, 3U);
}

TEST(DealerManagerTest, HeadsUpRolesSwapAfterRotation)
{
    DealerManager manager(2);
    ASSERT_TRUE(manager.assignDealer(mask("11"), 0));
    ASSERT_TRUE(manager.rotateDealer(mask("11")));

    const auto blinds = manager.blindPositions(mask("11")).value();

    EXPECT_EQ(blinds.dealer, 1U);
    EXPECT_EQ(blinds.smallBlind, 1U);
    EXPECT_EQ(blinds.bigBlind, 0U);
}

TEST(DealerManagerTest, ThreeHandedBecomesHeadsUpAfterAnElimination)
{
    DealerManager manager(3);
    ASSERT_TRUE(manager.assignDealer(mask("111"), 0));
    ASSERT_TRUE(manager.rotateDealer(mask("101")));   // seat 1 eliminated: button to seat 2

    const auto blinds = manager.blindPositions(mask("101")).value();

    EXPECT_EQ(blinds.dealer, 2U);
    EXPECT_EQ(blinds.smallBlind, 2U);
    EXPECT_EQ(blinds.bigBlind, 0U);
}

TEST(DealerManagerTest, BlindPositionsRejectInvalidTables)
{
    DealerManager manager(4);
    EXPECT_EQ(manager.blindPositions(mask("1111")).error(), PositionError::NoDealerAssigned);

    ASSERT_TRUE(manager.assignDealer(mask("1111"), 1));
    EXPECT_EQ(manager.blindPositions(mask("0100")).error(), PositionError::NotEnoughPlayers);
    EXPECT_EQ(manager.blindPositions(mask("11")).error(), PositionError::InvalidSeat);
    // Heads-up with the button holder not playing is inconsistent.
    EXPECT_EQ(manager.blindPositions(mask("1010")).error(), PositionError::InvalidSeat);
}
