#include "TestCards.hpp"
#include "poker/evaluation/HandComparator.hpp"
#include "poker/evaluation/HandEvaluator.hpp"

#include <gtest/gtest.h>

#include <vector>

using namespace poker::evaluation;
using poker::testing::hand5;

namespace
{
    HandEvaluationResult eval(const char* text) { return HandEvaluator::evaluate(hand5(text)); }

    ComparisonResult cmp(const char* first, const char* second)
    {
        return HandComparator::compare(eval(first), eval(second));
    }

    void expectFirstWins(const char* first, const char* second)
    {
        EXPECT_EQ(cmp(first, second), ComparisonResult::FirstWins) << first << " vs " << second;
        EXPECT_EQ(cmp(second, first), ComparisonResult::SecondWins) << second << " vs " << first;
    }

    void expectTie(const char* first, const char* second)
    {
        EXPECT_EQ(cmp(first, second), ComparisonResult::Tie) << first << " vs " << second;
        EXPECT_EQ(cmp(second, first), ComparisonResult::Tie) << second << " vs " << first;
    }
}

TEST(HandComparatorTest, EachCategoryBeatsTheOneBelow)
{
    const char* ascending[] = {
        "Ah Jd 9c 6s 3h",   // high card
        "2h 2d 9c 6s 3h",   // pair (even a pair of twos beats ace-high)
        "3h 3d 4c 4s 9h",   // two pair
        "5h 5d 5c 9s 3h",   // trips
        "5h 6d 7c 8s 9h",   // straight
        "2h 5h 7h 9h Jh",   // flush
        "2h 2d 2c 3s 3h",   // full house
        "2h 2d 2c 2s 3h",   // quads
        "5h 6h 7h 8h 9h",   // straight flush
    };
    for (std::size_t i = 0; i + 1 < std::size(ascending); ++i)
    {
        expectFirstWins(ascending[i + 1], ascending[i]);
    }
}

TEST(HandComparatorTest, RoyalFlushBeatsEveryOtherStraightFlush)
{
    expectFirstWins("Ah Kh Qh Jh Th", "Kd Qd Jd Td 9d");
}

TEST(HandComparatorTest, StraightFlushHigherTopCardWins)
{
    expectFirstWins("9s 8s 7s 6s 5s", "8d 7d 6d 5d 4d");
}

TEST(HandComparatorTest, WheelStraightFlushIsTheLowestStraightFlush)
{
    expectFirstWins("6h 5h 4h 3h 2h", "Ad 2d 3d 4d 5d");
}

TEST(HandComparatorTest, EqualStraightFlushesTieAcrossSuits)
{
    expectTie("9s 8s 7s 6s 5s", "9d 8d 7d 6d 5d");
}

TEST(HandComparatorTest, FourOfAKindHigherQuadsWins)
{
    expectFirstWins("Kh Kd Kc Ks 2h", "Qh Qd Qc Qs Ah");
}

TEST(HandComparatorTest, FourOfAKindEqualQuadsCompareKicker)
{
    expectFirstWins("9h 9d 9c 9s Ah", "9h 9d 9c 9s Kh");
}

TEST(HandComparatorTest, FullHouseHigherTripsWinsEvenWithLowerPair)
{
    expectFirstWins("3h 3d 3c 2s 2h", "2h 2d 2c As Ah");
}

TEST(HandComparatorTest, FullHouseEqualTripsCompareThePair)
{
    expectFirstWins("9h 9d 9c Ks Kh", "9h 9d 9c Qs Qh");
}

TEST(HandComparatorTest, FlushComparesCardsFromHighestToLowest)
{
    expectFirstWins("Ah Jh 8h 4h 3h", "Ah Jh 8h 4h 2h");   // only the last card differs
    expectFirstWins("Ah 9h 8h 4h 3h", "Kh Qh Jh 9h 7h");   // highest card decides first
}

TEST(HandComparatorTest, IdenticalFlushRanksInDifferentSuitsTie)
{
    expectTie("Ah Jh 8h 4h 3h", "As Js 8s 4s 3s");
}

TEST(HandComparatorTest, StraightHigherTopCardWins)
{
    expectFirstWins("Ah Kd Qc Js Th", "Kh Qd Jc Ts 9h");
}

TEST(HandComparatorTest, WheelIsLowerThanSixHighStraight)
{
    expectFirstWins("6h 5d 4c 3s 2h", "Ah 2d 3c 4s 5h");
}

TEST(HandComparatorTest, EqualStraightsTieDespiteDifferentSuits)
{
    expectTie("9h 8d 7c 6s 5h", "9s 8h 7d 6c 5s");
}

TEST(HandComparatorTest, ThreeOfAKindComparesTripsThenEachKicker)
{
    expectFirstWins("9h 9d 9c 2s 3h", "8h 8d 8c As Kh");
    expectFirstWins("9h 9d 9c Ks 3h", "9s 9d 9c Qs Jh");   // first kicker
    expectFirstWins("9h 9d 9c Ks 4h", "9s 9d 9c Ks 3h");   // second kicker
}

TEST(HandComparatorTest, TwoPairComparesHighPairThenLowPairThenKicker)
{
    expectFirstWins("Kh Kd 2c 2s 3h", "Qh Qd Jc Js Ah");   // high pair
    expectFirstWins("Kh Kd Jc Js 3h", "Ks Kc Tc Ts Ah");   // low pair
    expectFirstWins("Kh Kd Jc Js 4h", "Ks Kc Jh Jd 3h");   // kicker
}

TEST(HandComparatorTest, OnePairComparesPairThenAllThreeKickers)
{
    expectFirstWins("Ah Ad 2c 3s 4h", "Kh Kd Qc Js 9h");   // pair
    expectFirstWins("9h 9d Ac 3s 4h", "9s 9c Kc Qs Jh");   // first kicker
    expectFirstWins("9h 9d Ac Qs 4h", "9s 9c Ah Js Th");   // second kicker
    expectFirstWins("9h 9d Ac Qs 5h", "9s 9c Ah Qd 4s");   // third kicker
}

TEST(HandComparatorTest, HighCardComparesAllFiveCards)
{
    expectFirstWins("Ah Kd Qc Js 9h", "Ah Kd Qc Js 8h");
    expectFirstWins("Ah Kd Qc 9s 7h", "Ah Kd Jc Ts 9h");
}

TEST(HandComparatorTest, SuitsNeverBreakTies)
{
    expectTie("Ah Kd Qc Js 9h", "As Kh Qd Jc 9s");
    expectTie("Ah Ad Kc Qs 9h", "As Ac Kd Qh 9s");
    expectTie("Ah Ad Kc Kh 9h", "As Ac Kd Ks 9s");
}

TEST(HandComparatorTest, AHandTiesWithItself)
{
    expectTie("Ah Kd Qc Js 9h", "Ah Kd Qc Js 9h");
}

TEST(HandComparatorTest, DetermineWinnersReturnsTheSingleBestHand)
{
    const std::vector<HandEvaluationResult> hands{eval("Ah Kd Qc Js 9h"), eval("2h 2d 9c 6s 3h"), eval("Ah Ad Kc Qs 9h")};

    EXPECT_EQ(HandComparator::determineWinners(hands), (std::vector<std::size_t>{2}));
}

TEST(HandComparatorTest, DetermineWinnersReturnsEveryTiedHand)
{
    const std::vector<HandEvaluationResult> hands{eval("9h 8d 7c 6s 5h"), eval("2h 2d 9c 6s 3h"), eval("9s 8h 7d 6c 5s")};

    EXPECT_EQ(HandComparator::determineWinners(hands), (std::vector<std::size_t>{0, 2}));
}

TEST(HandComparatorTest, DetermineWinnersHandlesALaterStrongerHand)
{
    const std::vector<HandEvaluationResult> hands{eval("2h 2d 9c 6s 3h"), eval("9h 8d 7c 6s 5h"), eval("Ah 2d 3c 4s 5h")};

    // Ace-low straight (index 2) is lower than the nine-high straight (index 1).
    EXPECT_EQ(HandComparator::determineWinners(hands), (std::vector<std::size_t>{1}));
}

TEST(HandComparatorTest, DetermineWinnersOfNothingIsEmpty)
{
    EXPECT_TRUE(HandComparator::determineWinners({}).empty());
}
