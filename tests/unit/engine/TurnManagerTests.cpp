#include "poker/engine/TurnManager.hpp"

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

TEST(TurnManagerTest, PreFlopActionStartsLeftOfTheBigBlind)
{
    const BlindPositions positions{0, 1, 2};

    EXPECT_EQ(TurnManager::firstToActPreFlop(mask("111111"), positions), 3U);
}

TEST(TurnManagerTest, PreFlopThreeHandedTheDealerActsFirst)
{
    const BlindPositions positions{0, 1, 2};

    EXPECT_EQ(TurnManager::firstToActPreFlop(mask("111"), positions), 0U);
}

TEST(TurnManagerTest, PreFlopHeadsUpTheDealerActsFirst)
{
    const BlindPositions positions{0, 0, 1};

    EXPECT_EQ(TurnManager::firstToActPreFlop(mask("11"), positions), 0U);
}

TEST(TurnManagerTest, PreFlopSkipsSeatsThatCannotAct)
{
    const BlindPositions positions{0, 1, 2};

    EXPECT_EQ(TurnManager::firstToActPreFlop(mask("111011"), positions), 4U);
}

TEST(TurnManagerTest, PostFlopActionStartsLeftOfTheDealer)
{
    EXPECT_EQ(TurnManager::firstToActPostFlop(mask("1111"), 1), 2U);
    EXPECT_EQ(TurnManager::firstToActPostFlop(mask("1111"), 3), 0U);
}

TEST(TurnManagerTest, PostFlopHeadsUpTheBigBlindActsFirstAndTheDealerLast)
{
    // Dealer is seat 0 (small blind); seat 1 is the big blind.
    EXPECT_EQ(TurnManager::firstToActPostFlop(mask("11"), 0), 1U);
    EXPECT_EQ(TurnManager::nextToAct(mask("11"), 1), 0U);
}

TEST(TurnManagerTest, PostFlopSkipsFoldedAndAllInSeats)
{
    // Seat 1 folded and seat 2 is all-in: neither can act.
    EXPECT_EQ(TurnManager::firstToActPostFlop(mask("1001"), 0), 3U);
}

TEST(TurnManagerTest, NextToActFollowsTheTableClockwise)
{
    const SeatMask canAct = mask("1101");

    EXPECT_EQ(TurnManager::nextToAct(canAct, 0), 1U);
    EXPECT_EQ(TurnManager::nextToAct(canAct, 1), 3U);
    EXPECT_EQ(TurnManager::nextToAct(canAct, 3), 0U);
}

TEST(TurnManagerTest, NobodyAbleToActGivesNothing)
{
    EXPECT_FALSE(TurnManager::firstToActPostFlop(mask("0000"), 1).has_value());
    EXPECT_FALSE(TurnManager::nextToAct(mask("0000"), 2).has_value());
}
