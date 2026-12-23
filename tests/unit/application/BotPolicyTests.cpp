#include "poker/application/BotTrainer.hpp"

#include <gtest/gtest.h>

#include <sstream>

using namespace poker::application;
using poker::domain::GameVariant;

namespace
{
    std::string textOf(const BotPolicy& policy, GameVariant variant)
    {
        std::ostringstream out;
        policy.save(out, variant);
        return out.str();
    }
}

TEST(BotPolicyTest, ValuesMoveTowardWhatWasObserved)
{
    BotPolicy policy;
    policy.learn(3, BotPolicy::Choice::Call, 10.0);
    policy.learn(3, BotPolicy::Choice::Call, 0.0);
    EXPECT_DOUBLE_EQ(policy.value(3, BotPolicy::Choice::Call), 5.0);
    EXPECT_EQ(policy.visits(3, BotPolicy::Choice::Call), 2U);
}

TEST(BotPolicyTest, TrainingPlaysOnlyLegalMovesAndIsReproducible)
{
    for (const auto variant : {GameVariant::TexasHoldem, GameVariant::Omaha, GameVariant::FiveCardDraw})
    {
        // An illegal move makes trainPolicy throw.
        const auto first = trainPolicy(variant, 500, 9);
        EXPECT_EQ(textOf(first, variant), textOf(trainPolicy(variant, 500, 9), variant));
        EXPECT_NE(textOf(first, variant), textOf(BotPolicy{}, variant));
    }
}

TEST(BotPolicyTest, ASavedPolicyLoadsForItsOwnVariantOnly)
{
    const auto policy = trainPolicy(GameVariant::TexasHoldem, 300, 2);
    const std::string text = textOf(policy, GameVariant::TexasHoldem);

    std::istringstream good(text);
    const auto loaded = BotPolicy::load(good, GameVariant::TexasHoldem);
    ASSERT_TRUE(loaded);
    EXPECT_EQ(textOf(*loaded, GameVariant::TexasHoldem), text);

    for (const std::string& bad : {std::string("nonsense"), text.substr(0, text.size() / 2)})
    {
        std::istringstream in(bad);
        EXPECT_FALSE(BotPolicy::load(in, GameVariant::TexasHoldem));
    }
    std::istringstream other(text);
    EXPECT_FALSE(BotPolicy::load(other, GameVariant::Omaha));
}

// A short training run is enough to beat the simple rules; seeds are fixed, so this cannot flake.
TEST(BotPolicyTest, TrainingImprovesOnTheRuleBasedBot)
{
    const auto result = evaluatePolicy(trainPolicy(GameVariant::TexasHoldem, 60'000, 1), GameVariant::TexasHoldem, 4'000, 77);
    EXPECT_GT(result.bigBlindsPer100, 0.0);
}
