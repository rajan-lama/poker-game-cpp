#include "poker/domain/GameConfig.hpp"

#include <gtest/gtest.h>

using namespace poker::domain;

namespace
{
    void expectInvalid(const GameConfig& config, ConfigError expected)
    {
        const auto result = config.validate();
        ASSERT_FALSE(result.hasValue());
        EXPECT_EQ(result.error(), expected);
    }
}

TEST(GameConfigTest, VariantDefaultsUseTheDocumentedBettingStructures)
{
    EXPECT_EQ(GameConfig::defaultsFor(GameVariant::TexasHoldem).bettingStructure, BettingStructure::NoLimit);
    EXPECT_EQ(GameConfig::defaultsFor(GameVariant::Omaha).bettingStructure, BettingStructure::PotLimit);
    EXPECT_EQ(GameConfig::defaultsFor(GameVariant::FiveCardDraw).bettingStructure, BettingStructure::FixedLimit);
}

TEST(GameConfigTest, DefaultsForEveryVariantAreValid)
{
    for (const GameVariant variant : {GameVariant::TexasHoldem, GameVariant::Omaha, GameVariant::FiveCardDraw})
    {
        EXPECT_TRUE(GameConfig::defaultsFor(variant).validate()) << static_cast<int>(variant);
    }
}

TEST(GameConfigTest, DefaultDrawLimitIsThreeAndBetCapIsFour)
{
    const GameConfig config = GameConfig::defaultsFor(GameVariant::FiveCardDraw);

    EXPECT_EQ(config.maxDrawCards, 3U);
    EXPECT_EQ(config.fixedLimit.maxBetsPerRound, 4U);
    EXPECT_FALSE(config.fixedLimit.capAppliesHeadsUp);
}

TEST(GameConfigTest, SeedIsOptionalAndRecordable)
{
    GameConfig config;
    EXPECT_FALSE(config.randomSeed.has_value());

    config.randomSeed = 42;
    EXPECT_EQ(*config.randomSeed, 42U);
    EXPECT_TRUE(config.validate());
}

TEST(GameConfigTest, PlayerLimitsMustBeWithinTwoToNine)
{
    GameConfig config;
    config.minPlayers = 1;
    expectInvalid(config, ConfigError::InvalidPlayerLimits);

    config = GameConfig{};
    config.maxPlayers = 10;
    expectInvalid(config, ConfigError::InvalidPlayerLimits);

    config = GameConfig{};
    config.minPlayers = 6;
    config.maxPlayers = 5;
    expectInvalid(config, ConfigError::InvalidPlayerLimits);
}

TEST(GameConfigTest, BoundaryPlayerLimitsAreAccepted)
{
    GameConfig config;
    config.minPlayers = 2;
    config.maxPlayers = 2;
    EXPECT_TRUE(config.validate());

    config.minPlayers = 9;
    config.maxPlayers = 9;
    EXPECT_TRUE(config.validate());
}

TEST(GameConfigTest, StartingChipsMustBePositive)
{
    GameConfig config;
    config.startingChips = ChipAmount(0);

    expectInvalid(config, ConfigError::InvalidStartingChips);
}

TEST(GameConfigTest, DrawSupportsOnlyFixedLimit)
{
    GameConfig config = GameConfig::defaultsFor(GameVariant::FiveCardDraw);

    config.bettingStructure = BettingStructure::NoLimit;
    expectInvalid(config, ConfigError::UnsupportedBettingStructure);

    config.bettingStructure = BettingStructure::PotLimit;
    expectInvalid(config, ConfigError::UnsupportedBettingStructure);
}

TEST(GameConfigTest, HoldemAndOmahaAcceptEveryStructure)
{
    for (const GameVariant variant : {GameVariant::TexasHoldem, GameVariant::Omaha})
    {
        for (const BettingStructure structure :
             {BettingStructure::NoLimit, BettingStructure::PotLimit, BettingStructure::FixedLimit})
        {
            GameConfig config = GameConfig::defaultsFor(variant);
            config.bettingStructure = structure;
            EXPECT_TRUE(config.validate()) << static_cast<int>(variant) << "/" << static_cast<int>(structure);
        }
    }
}

TEST(GameConfigTest, BlindsMustBePositiveAndBigAtLeastSmall)
{
    GameConfig config;
    config.smallBlind = ChipAmount(0);
    expectInvalid(config, ConfigError::InvalidBlinds);

    config = GameConfig{};
    config.smallBlind = ChipAmount(20);
    config.bigBlind = ChipAmount(10);
    expectInvalid(config, ConfigError::InvalidBlinds);
}

TEST(GameConfigTest, OmahaAlsoValidatesBlinds)
{
    GameConfig config = GameConfig::defaultsFor(GameVariant::Omaha);
    config.bigBlind = ChipAmount(1);

    expectInvalid(config, ConfigError::InvalidBlinds);
}

TEST(GameConfigTest, DrawDoesNotRequireBlinds)
{
    GameConfig config = GameConfig::defaultsFor(GameVariant::FiveCardDraw);
    config.smallBlind = ChipAmount(0);
    config.bigBlind = ChipAmount(0);

    EXPECT_TRUE(config.validate());
}

TEST(GameConfigTest, FixedLimitParametersAreValidated)
{
    GameConfig config = GameConfig::defaultsFor(GameVariant::FiveCardDraw);

    config.fixedLimit.smallBet = ChipAmount(0);
    expectInvalid(config, ConfigError::InvalidFixedLimit);

    config = GameConfig::defaultsFor(GameVariant::FiveCardDraw);
    config.fixedLimit.bigBet = ChipAmount(5);
    config.fixedLimit.smallBet = ChipAmount(10);
    expectInvalid(config, ConfigError::InvalidFixedLimit);

    config = GameConfig::defaultsFor(GameVariant::FiveCardDraw);
    config.fixedLimit.maxBetsPerRound = 0;
    expectInvalid(config, ConfigError::InvalidFixedLimit);
}

TEST(GameConfigTest, FixedLimitParametersAreIgnoredForOtherStructures)
{
    GameConfig config;   // No-Limit Hold'em
    config.fixedLimit.smallBet = ChipAmount(0);

    EXPECT_TRUE(config.validate());
}

TEST(GameConfigTest, DrawLimitMayBeZeroThroughFive)
{
    GameConfig config = GameConfig::defaultsFor(GameVariant::FiveCardDraw);

    config.maxDrawCards = 0;
    EXPECT_TRUE(config.validate());
    config.maxDrawCards = 5;
    EXPECT_TRUE(config.validate());
    config.maxDrawCards = 6;
    expectInvalid(config, ConfigError::InvalidDrawLimit);
}
