#include "poker/evaluation/ShowdownEvaluator.hpp"

#include "TestCards.hpp"

#include <gtest/gtest.h>

using namespace poker::evaluation;
using poker::testing::cards;

TEST(ShowdownEvaluatorHoldemTest, UsesAnyFiveOfSevenCards)
{
    const auto result = ShowdownEvaluator::evaluate(cards("As Ks"), cards("Qs Js Ts 2d 3c"), std::nullopt);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().displayName(), "Royal Flush");
}

TEST(ShowdownEvaluatorHoldemTest, MayPlayTheBoard)
{
    const auto result = ShowdownEvaluator::evaluate(cards("2c 3d"), cards("As Ks Qs Js Ts"), std::nullopt);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().displayName(), "Royal Flush");
}

TEST(ShowdownEvaluatorOmahaTest, MustUseExactlyTwoHoleCardsAndThreeBoardCards)
{
    // Hold'em rules would give a royal flush (As plus four board spades). Omaha cannot use
    // only one hole card, and there is no second spade in hand.
    const auto omaha = ShowdownEvaluator::evaluate(cards("As 2d 3c 4h"), cards("Ks Qs Js Ts 9h"), 2);
    const auto holdem = ShowdownEvaluator::evaluate(cards("As 2d 3c 4h"), cards("Ks Qs Js Ts 9h"), std::nullopt);

    ASSERT_TRUE(omaha);
    ASSERT_TRUE(holdem);
    EXPECT_EQ(holdem.value().displayName(), "Royal Flush");
    EXPECT_EQ(omaha.value().getCategory(), HandCategory::HighCard);
}

TEST(ShowdownEvaluatorOmahaTest, FindsTheBestLegalCombination)
{
    const auto result = ShowdownEvaluator::evaluate(cards("As Ks 2d 3c"), cards("Qs Js Ts 4d 5h"), 2);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().displayName(), "Royal Flush");
}

TEST(ShowdownEvaluatorOmahaTest, ABoardPairIsNotEnoughForTripsWithoutAHolePair)
{
    // Board has a pair of nines; the hole cards hold one nine. Trips need 9 + 9 + 9: two
    // board nines and one hole nine is legal (2 board cards + 1 hole card + 1 more hole card + 1 board).
    const auto result = ShowdownEvaluator::evaluate(cards("9h 2d 3c 4s"), cards("9s 9c Kd 7h 5d"), 2);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().getCategory(), HandCategory::ThreeOfAKind);
}

TEST(ShowdownEvaluatorOmahaTest, TooFewCardsAreReported)
{
    EXPECT_EQ(ShowdownEvaluator::evaluate(cards("As"), cards("Qs Js Ts 4d 5h"), 2).error(), EvaluationError::TooFewCards);
    EXPECT_EQ(ShowdownEvaluator::evaluate(cards("As Ks"), cards("Qs Js"), 2).error(), EvaluationError::TooFewCards);
}

TEST(ShowdownEvaluatorOmahaTest, ADuplicateCardAcrossHandAndBoardIsReported)
{
    EXPECT_EQ(ShowdownEvaluator::evaluate(cards("As Ks 2d 3c"), cards("As Js Ts 4d 5h"), 2).error(),
              EvaluationError::DuplicateCard);
}
