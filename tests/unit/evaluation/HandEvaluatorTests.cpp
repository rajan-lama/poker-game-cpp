#include "TestCards.hpp"
#include "poker/evaluation/HandEvaluator.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

using namespace poker::evaluation;
using poker::domain::Rank;
using poker::testing::hand5;
using poker::testing::cards;

namespace
{
    HandEvaluationResult eval(const char* text) { return HandEvaluator::evaluate(hand5(text)); }

    std::vector<Rank> ranksOf(const HandEvaluationResult& result)
    {
        const auto span = result.getComparisonRanks();
        return {span.begin(), span.end()};
    }
}

// ---- Category identification (HE-001 .. HE-010 and variants) ----

TEST(HandEvaluatorCategoryTest, RoyalFlushIsAnAceHighStraightFlushShownAsRoyal)
{
    const auto result = eval("Ah Kh Qh Jh Th");

    EXPECT_EQ(result.getCategory(), HandCategory::StraightFlush);
    EXPECT_EQ(result.displayName(), "Royal Flush");
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Ace}));
}

TEST(HandEvaluatorCategoryTest, StraightFlush)
{
    const auto result = eval("9s 8s 7s 6s 5s");

    EXPECT_EQ(result.getCategory(), HandCategory::StraightFlush);
    EXPECT_EQ(result.displayName(), "Straight Flush");
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Nine}));
}

TEST(HandEvaluatorCategoryTest, WheelStraightFlushIsFiveHighAndNotRoyal)
{
    const auto result = eval("Ad 2d 3d 4d 5d");

    EXPECT_EQ(result.getCategory(), HandCategory::StraightFlush);
    EXPECT_EQ(result.displayName(), "Straight Flush");
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Five}));
}

TEST(HandEvaluatorCategoryTest, FourOfAKind)
{
    const auto result = eval("Kh Kd Kc Ks 3h");

    EXPECT_EQ(result.getCategory(), HandCategory::FourOfAKind);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::King, Rank::Three}));
}

TEST(HandEvaluatorCategoryTest, FullHouse)
{
    const auto result = eval("Qh Qd Qc Ts Th");

    EXPECT_EQ(result.getCategory(), HandCategory::FullHouse);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Queen, Rank::Ten}));
}

TEST(HandEvaluatorCategoryTest, FullHouseWithLowTripsAndHighPair)
{
    const auto result = eval("2h 2d 2c As Ah");

    EXPECT_EQ(result.getCategory(), HandCategory::FullHouse);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Two, Rank::Ace}));
}

TEST(HandEvaluatorCategoryTest, Flush)
{
    const auto result = eval("Ah Jh 8h 4h 2h");

    EXPECT_EQ(result.getCategory(), HandCategory::Flush);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Ace, Rank::Jack, Rank::Eight, Rank::Four, Rank::Two}));
}

TEST(HandEvaluatorCategoryTest, Straight)
{
    const auto result = eval("9h 8d 7c 6s 5h");

    EXPECT_EQ(result.getCategory(), HandCategory::Straight);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Nine}));
}

TEST(HandEvaluatorCategoryTest, BroadwayStraightIsAceHigh)
{
    const auto result = eval("Ah Kd Qc Js Th");

    EXPECT_EQ(result.getCategory(), HandCategory::Straight);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Ace}));
}

TEST(HandEvaluatorCategoryTest, WheelStraightIsFiveHigh)
{
    const auto result = eval("Ah 2d 3c 4s 5h");

    EXPECT_EQ(result.getCategory(), HandCategory::Straight);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Five}));
}

TEST(HandEvaluatorCategoryTest, AceDoesNotWrapAround)
{
    // Q-K-A-2-3 is not a straight.
    const auto result = eval("Qh Kd Ac 2s 3h");

    EXPECT_EQ(result.getCategory(), HandCategory::HighCard);
}

TEST(HandEvaluatorCategoryTest, GappedRanksAreNotAStraight)
{
    EXPECT_EQ(eval("9h 8d 7c 6s 4h").getCategory(), HandCategory::HighCard);
    EXPECT_EQ(eval("Ah Kd Qc Js 9h").getCategory(), HandCategory::HighCard);
}

TEST(HandEvaluatorCategoryTest, FiveSameSuitNonConsecutiveIsAFlushNotAStraightFlush)
{
    EXPECT_EQ(eval("9h 8h 7h 6h 4h").getCategory(), HandCategory::Flush);
}

TEST(HandEvaluatorCategoryTest, ThreeOfAKind)
{
    const auto result = eval("Jh Jd Jc 9s 4h");

    EXPECT_EQ(result.getCategory(), HandCategory::ThreeOfAKind);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Jack, Rank::Nine, Rank::Four}));
}

TEST(HandEvaluatorCategoryTest, TwoPair)
{
    const auto result = eval("Th Td Kc Ks 4h");

    EXPECT_EQ(result.getCategory(), HandCategory::TwoPair);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::King, Rank::Ten, Rank::Four}));
}

TEST(HandEvaluatorCategoryTest, OnePair)
{
    const auto result = eval("Ah Ad Kc 9s 4h");

    EXPECT_EQ(result.getCategory(), HandCategory::OnePair);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Ace, Rank::King, Rank::Nine, Rank::Four}));
}

TEST(HandEvaluatorCategoryTest, HighCard)
{
    const auto result = eval("Ah Jd 9c 6s 3h");

    EXPECT_EQ(result.getCategory(), HandCategory::HighCard);
    EXPECT_EQ(ranksOf(result), (std::vector<Rank>{Rank::Ace, Rank::Jack, Rank::Nine, Rank::Six, Rank::Three}));
}

TEST(HandEvaluatorCategoryTest, CategoryNamesAreReadable)
{
    EXPECT_EQ(eval("Ah Jd 9c 6s 3h").displayName(), "High Card");
    EXPECT_EQ(eval("Ah Ad Kc 9s 4h").displayName(), "One Pair");
    EXPECT_EQ(eval("Qh Qd Qc Ts Th").displayName(), "Full House");
}

// ---- Result details ----

TEST(HandEvaluatorResultTest, SelectedCardsAreTheInputCardsOrderedBySignificance)
{
    const auto result = eval("4h Kd 9c Ks 4s");   // two pair, kicker 9

    const auto& selected = result.getSelectedCards();
    EXPECT_EQ(selected[0].getRank(), Rank::King);
    EXPECT_EQ(selected[1].getRank(), Rank::King);
    EXPECT_EQ(selected[2].getRank(), Rank::Four);
    EXPECT_EQ(selected[3].getRank(), Rank::Four);
    EXPECT_EQ(selected[4].getRank(), Rank::Nine);
}

TEST(HandEvaluatorResultTest, WheelCardsRunFiveDownToAce)
{
    const auto selected = eval("Ah 2d 3c 4s 5h").getSelectedCards();

    EXPECT_EQ(selected[0].getRank(), Rank::Five);
    EXPECT_EQ(selected[4].getRank(), Rank::Ace);
}

TEST(HandEvaluatorResultTest, ResultDoesNotDependOnInputOrder)
{
    const auto a = eval("9h 8d 7c 6s 5h");
    const auto b = eval("5h 6s 7c 8d 9h");

    EXPECT_EQ(a.getCategory(), b.getCategory());
    EXPECT_EQ(ranksOf(a), ranksOf(b));
}

TEST(HandEvaluatorResultTest, DuplicateCardInFiveIsAProgrammerError)
{
    EXPECT_THROW((void)HandEvaluator::evaluate(hand5("Ah Ah Kc 9s 4h")), std::invalid_argument);
}

// ---- Best hand from more than five cards ----

TEST(HandEvaluatorBestOfTest, ExactlyFiveCardsIsEvaluatedDirectly)
{
    const auto all = cards("Ah Ad Kc 9s 4h");

    const auto result = HandEvaluator::bestOf(all);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().getCategory(), HandCategory::OnePair);
}

TEST(HandEvaluatorBestOfTest, BoardAloneCanBeTheBestHand)
{
    // Hole 2c 7d are irrelevant; the board is a Broadway straight.
    const auto all = cards("2c 7d Ah Kd Qc Js Th");

    const auto result = HandEvaluator::bestOf(all);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().getCategory(), HandCategory::Straight);
    EXPECT_EQ(ranksOf(result.value()), (std::vector<Rank>{Rank::Ace}));
}

TEST(HandEvaluatorBestOfTest, FlushBeatsTripsInSevenCards)
{
    const auto result = HandEvaluator::bestOf(cards("Ah Kh Qh Jh 2h 2d 2c"));

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().getCategory(), HandCategory::Flush);
}

TEST(HandEvaluatorBestOfTest, FullHouseIsFoundAmongSevenCards)
{
    const auto result = HandEvaluator::bestOf(cards("9h 9d 9c Kh Kd 2h 3h"));

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().getCategory(), HandCategory::FullHouse);
    EXPECT_EQ(ranksOf(result.value()), (std::vector<Rank>{Rank::Nine, Rank::King}));
}

TEST(HandEvaluatorBestOfTest, StraightFlushIsFoundInsideALargerFlush)
{
    const auto result = HandEvaluator::bestOf(cards("9h 8h 7h 6h 5h Ah 2d"));

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().getCategory(), HandCategory::StraightFlush);
    EXPECT_EQ(ranksOf(result.value()), (std::vector<Rank>{Rank::Nine}));
}

TEST(HandEvaluatorBestOfTest, ThreePairsUseTheBestKicker)
{
    // Aces and kings play; the kicker must be the queen, not the deuce.
    const auto result = HandEvaluator::bestOf(cards("Ah Ad Kh Kd Qh Qd 2c"));

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().getCategory(), HandCategory::TwoPair);
    EXPECT_EQ(ranksOf(result.value()), (std::vector<Rank>{Rank::Ace, Rank::King, Rank::Queen}));
}

TEST(HandEvaluatorBestOfTest, WheelIsFoundInSevenCards)
{
    const auto result = HandEvaluator::bestOf(cards("Ah 2d 3c 4s 5h 9d Kc"));

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().getCategory(), HandCategory::Straight);
    EXPECT_EQ(ranksOf(result.value()), (std::vector<Rank>{Rank::Five}));
}

TEST(HandEvaluatorBestOfTest, SixHighStraightBeatsTheWheelWhenBothArePossible)
{
    const auto result = HandEvaluator::bestOf(cards("Ah 2d 3c 4s 5h 6d Kc"));

    ASSERT_TRUE(result);
    EXPECT_EQ(ranksOf(result.value()), (std::vector<Rank>{Rank::Six}));
}

TEST(HandEvaluatorBestOfTest, WeakHoleCardsMayPlayTheBoard)
{
    // Board is a full house; the hole cards (2c 3d) only make it worse if used.
    const auto result = HandEvaluator::bestOf(cards("2c 3d Ah Ad Ac Kh Kd"));

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().getCategory(), HandCategory::FullHouse);
    EXPECT_EQ(ranksOf(result.value()), (std::vector<Rank>{Rank::Ace, Rank::King}));
}

TEST(HandEvaluatorBestOfTest, ResultIsIndependentOfInputOrder)
{
    auto input = cards("Ah Kh Qh Jh 2h 2d 2c");
    const auto forward = HandEvaluator::bestOf(input);
    std::reverse(input.begin(), input.end());
    const auto backward = HandEvaluator::bestOf(input);

    ASSERT_TRUE(forward);
    ASSERT_TRUE(backward);
    EXPECT_EQ(forward.value().getCategory(), backward.value().getCategory());
    EXPECT_EQ(ranksOf(forward.value()), ranksOf(backward.value()));
}

TEST(HandEvaluatorBestOfTest, SelectedCardsComeFromTheInputWithoutRepeats)
{
    const auto input = cards("Ah Kh Qh Jh 2h 2d 2c");

    const auto result = HandEvaluator::bestOf(input);

    ASSERT_TRUE(result);
    const auto& selected = result.value().getSelectedCards();
    for (std::size_t i = 0; i < selected.size(); ++i)
    {
        EXPECT_NE(std::find(input.begin(), input.end(), selected[i]), input.end());
        for (std::size_t j = i + 1; j < selected.size(); ++j)
        {
            EXPECT_FALSE(selected[i] == selected[j]);
        }
    }
}

TEST(HandEvaluatorBestOfTest, InputCardsAreNotModified)
{
    const auto input = cards("Ah Kh Qh Jh 2h 2d 2c");
    const auto copy = input;

    (void)HandEvaluator::bestOf(input);

    EXPECT_EQ(input, copy);
}

TEST(HandEvaluatorBestOfTest, FewerThanFiveCardsIsRejected)
{
    const auto result = HandEvaluator::bestOf(cards("Ah Kh Qh Jh"));

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EvaluationError::TooFewCards);
}

TEST(HandEvaluatorBestOfTest, DuplicateCardsAreRejectedAsAnInvalidState)
{
    const auto result = HandEvaluator::bestOf(cards("Ah Ah Qh Jh 2h 2d 2c"));

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EvaluationError::DuplicateCard);
}

// ---- Candidate sets (how Omaha will use the evaluator) ----

TEST(HandEvaluatorCandidatesTest, PicksTheBestAmongTheGivenCombinationsOnly)
{
    // The quads exist in the holder's cards but are not among the legal candidates.
    const std::vector<std::array<poker::domain::Card, 5>> legal{hand5("Ah Ad 7c 8s 9h"), hand5("Kh Kd 2c 3s 4h")};

    const auto result = HandEvaluator::bestOfCandidates(legal);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().getCategory(), HandCategory::OnePair);
    EXPECT_EQ(ranksOf(result.value()).front(), Rank::Ace);
}

TEST(HandEvaluatorCandidatesTest, EmptyCandidateListIsRejected)
{
    const std::vector<std::array<poker::domain::Card, 5>> none;

    const auto result = HandEvaluator::bestOfCandidates(none);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EvaluationError::NoCandidates);
}

TEST(HandEvaluatorCandidatesTest, CandidateWithDuplicateCardIsRejected)
{
    const std::vector<std::array<poker::domain::Card, 5>> bad{hand5("Ah Ah 7c 8s 9h")};

    const auto result = HandEvaluator::bestOfCandidates(bad);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EvaluationError::DuplicateCard);
}
