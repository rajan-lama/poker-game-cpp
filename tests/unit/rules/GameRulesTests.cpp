#include "poker/rules/CommunityCardRules.hpp"
#include "poker/rules/FiveCardDrawRules.hpp"

#include <gtest/gtest.h>

using namespace poker::rules;
using poker::domain::ChipAmount;
using poker::domain::FixedLimitConfig;
using poker::domain::GameVariant;
using poker::engine::GamePhase;

TEST(GameRulesFactoryTest, ReturnsRulesForEverySupportedVariant)
{
    for (const auto variant : {GameVariant::TexasHoldem, GameVariant::Omaha, GameVariant::FiveCardDraw})
    {
        const auto rules = makeRules(variant);
        ASSERT_NE(rules, nullptr);
        EXPECT_EQ(rules->variant(), variant);
    }
}

TEST(HoldemRulesTest, TwoPrivateCardsBlindsAndAnyFiveCardsAtShowdown)
{
    const auto rules = makeRules(GameVariant::TexasHoldem);

    EXPECT_EQ(rules->privateCardCount(), 2U);
    EXPECT_TRUE(rules->usesBlinds());
    EXPECT_EQ(rules->firstBettingPhase(), GamePhase::PreFlop);
    EXPECT_FALSE(rules->showdownHoleCards().has_value());
}

TEST(OmahaRulesTest, FourPrivateCardsOfWhichExactlyTwoAreUsed)
{
    const auto rules = makeRules(GameVariant::Omaha);

    EXPECT_EQ(rules->privateCardCount(), 4U);
    EXPECT_TRUE(rules->usesBlinds());
    EXPECT_EQ(rules->showdownHoleCards(), std::size_t{2});
}

TEST(CommunityCardRulesTest, StreetsAreFlopTurnRiverThenShowdown)
{
    for (const auto variant : {GameVariant::TexasHoldem, GameVariant::Omaha})
    {
        const auto rules = makeRules(variant);

        const auto flop = rules->planAfter(GamePhase::PreFlop).value();
        const auto turn = rules->planAfter(GamePhase::Flop).value();
        const auto river = rules->planAfter(GamePhase::Turn).value();
        const auto end = rules->planAfter(GamePhase::River).value();

        EXPECT_EQ(flop.step, StreetStep::DealCommunityCards);
        EXPECT_EQ(flop.communityCards, 3U);
        EXPECT_EQ(turn.communityCards, 1U);
        EXPECT_EQ(river.communityCards, 1U);
        EXPECT_EQ(end.step, StreetStep::Showdown);
    }
}

TEST(CommunityCardRulesTest, PhasesThatAreNotBettingPhasesHaveNoPlan)
{
    const auto rules = makeRules(GameVariant::TexasHoldem);

    for (const auto phase : {GamePhase::Waiting, GamePhase::Dealing, GamePhase::Showdown, GamePhase::Draw,
                             GamePhase::FirstBettingRound, GamePhase::Completed})
    {
        EXPECT_FALSE(rules->planAfter(phase).has_value());
    }
}

TEST(CommunityCardRulesTest, FixedLimitUsesTheSmallBetEarlyAndTheBigBetLate)
{
    const auto rules = makeRules(GameVariant::TexasHoldem);
    FixedLimitConfig limits;
    limits.smallBet = ChipAmount(10);
    limits.bigBet = ChipAmount(20);

    EXPECT_EQ(rules->fixedBetSize(GamePhase::PreFlop, limits), ChipAmount(10));
    EXPECT_EQ(rules->fixedBetSize(GamePhase::Flop, limits), ChipAmount(10));
    EXPECT_EQ(rules->fixedBetSize(GamePhase::Turn, limits), ChipAmount(20));
    EXPECT_EQ(rules->fixedBetSize(GamePhase::River, limits), ChipAmount(20));
}

TEST(FiveCardDrawRulesTest, FiveCardsNoBlindsAndNoCommunityCards)
{
    const auto rules = makeRules(GameVariant::FiveCardDraw);

    EXPECT_EQ(rules->privateCardCount(), 5U);
    EXPECT_FALSE(rules->usesBlinds());
    EXPECT_EQ(rules->firstBettingPhase(), GamePhase::FirstBettingRound);
    EXPECT_FALSE(rules->showdownHoleCards().has_value());
}

TEST(FiveCardDrawRulesTest, ABettingRoundIsFollowedByTheDrawThenByShowdown)
{
    const auto rules = makeRules(GameVariant::FiveCardDraw);

    EXPECT_EQ(rules->planAfter(GamePhase::FirstBettingRound)->step, StreetStep::Draw);
    EXPECT_EQ(rules->planAfter(GamePhase::SecondBettingRound)->step, StreetStep::Showdown);
    EXPECT_FALSE(rules->planAfter(GamePhase::PreFlop).has_value());
    EXPECT_FALSE(rules->planAfter(GamePhase::Draw).has_value());
}

TEST(FiveCardDrawRulesTest, SmallBetBeforeTheDrawAndBigBetAfter)
{
    const auto rules = makeRules(GameVariant::FiveCardDraw);
    FixedLimitConfig limits;
    limits.smallBet = ChipAmount(5);
    limits.bigBet = ChipAmount(10);

    EXPECT_EQ(rules->fixedBetSize(GamePhase::FirstBettingRound, limits), ChipAmount(5));
    EXPECT_EQ(rules->fixedBetSize(GamePhase::SecondBettingRound, limits), ChipAmount(10));
}
