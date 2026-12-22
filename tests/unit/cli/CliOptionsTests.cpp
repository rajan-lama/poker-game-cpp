#include "CliOptions.hpp"

#include <gtest/gtest.h>

using namespace poker::cli;
using poker::domain::BettingStructure;
using poker::domain::GameVariant;

namespace
{
    poker::common::Result<CliOptions, std::string> parse(std::vector<std::string_view> args)
    {
        return parseOptions(args);
    }
}

TEST(CliOptionsTest, DefaultsMatchTheDocumentedOnes)
{
    const auto options = parse({}).value();

    EXPECT_EQ(options.players, 4U);
    EXPECT_FALSE(options.seed.has_value());
    EXPECT_EQ(options.startingChips, 1000);
    EXPECT_EQ(options.smallBlind, 5);
    EXPECT_EQ(options.bigBlind, 10);
    EXPECT_EQ(options.variant, GameVariant::TexasHoldem);
    EXPECT_FALSE(options.structure.has_value());   // each variant's own default applies
    EXPECT_FALSE(options.ante.has_value());
    EXPECT_TRUE(options.clearScreen);
}

TEST(CliOptionsTest, ParsesEveryOption)
{
    const auto options = parse({"--players", "6", "--seed", "42", "--chips", "500", "--small-blind", "10",
                                "--big-blind", "20", "--ante", "2", "--variant", "omaha", "--structure", "potlimit",
                                "--no-clear"}).value();

    EXPECT_EQ(options.players, 6U);
    EXPECT_EQ(options.seed, 42U);
    EXPECT_EQ(options.startingChips, 500);
    EXPECT_EQ(options.smallBlind, 10);
    EXPECT_EQ(options.bigBlind, 20);
    EXPECT_EQ(options.ante, 2);
    EXPECT_EQ(options.variant, GameVariant::Omaha);
    EXPECT_EQ(options.structure, BettingStructure::PotLimit);
    EXPECT_FALSE(options.clearScreen);
}

TEST(CliOptionsTest, NamesSetThePlayerCountAndRegistrations)
{
    const auto options = parse({"--names", "Ann,Bob,Cy"}).value();
    const auto registrations = toRegistrations(options);

    EXPECT_EQ(options.players, 3U);
    ASSERT_EQ(registrations.size(), 3U);
    EXPECT_EQ(registrations[1].name, "Bob");
    EXPECT_EQ(registrations[2].id.value(), 3U);
}

TEST(CliOptionsTest, UnnamedPlayersGetNumberedNames)
{
    const auto registrations = toRegistrations(parse({"--players", "2"}).value());

    EXPECT_EQ(registrations[0].name, "Player 1");
    EXPECT_EQ(registrations[1].name, "Player 2");
}

TEST(CliOptionsTest, RejectsBadInputWithAMessage)
{
    for (const auto& args : std::vector<std::vector<std::string_view>>{
             {"--players", "1"}, {"--players", "10"}, {"--players", "x"}, {"--seed", "-1"}, {"--chips", "abc"},
             {"--big-blind", "-5"}, {"--variant", "stud"}, {"--structure", "wild"}, {"--bogus"}, {"--players"},
             {"--names", "A,,C"}, {"--names", "Solo"}, {"--names", "A,B", "--players", "3"}})
    {
        const auto result = parse(args);
        ASSERT_FALSE(result) << "should have failed: " << args[0];
        EXPECT_FALSE(result.error().empty());
    }
}

TEST(CliOptionsTest, HelpIsRecognised)
{
    EXPECT_TRUE(parse({"--help"}).value().help);
    EXPECT_NE(usageText().find("--players"), std::string::npos);
}

TEST(CliOptionsTest, ConfigReflectsTheOptionsAndRecordsTheSeed)
{
    const auto options = parse({"--chips", "300", "--seed", "9", "--structure", "fixedlimit", "--ante", "1"}).value();

    const auto config = toConfig(options);

    EXPECT_EQ(config.startingChips.value(), 300);
    EXPECT_EQ(config.bettingStructure, BettingStructure::FixedLimit);
    EXPECT_EQ(config.ante.value(), 1);
    EXPECT_EQ(config.randomSeed, 9U);
}

TEST(CliOptionsTest, EachVariantKeepsItsOwnDefaultStructureAndAnte)
{
    const auto holdem = toConfig(parse({}).value());
    const auto omaha = toConfig(parse({"--variant", "omaha"}).value());
    const auto draw = toConfig(parse({"--variant", "draw"}).value());

    EXPECT_EQ(holdem.bettingStructure, BettingStructure::NoLimit);
    EXPECT_EQ(omaha.bettingStructure, BettingStructure::PotLimit);
    EXPECT_EQ(draw.bettingStructure, BettingStructure::FixedLimit);
    EXPECT_EQ(draw.variant, GameVariant::FiveCardDraw);
    EXPECT_EQ(holdem.ante.value(), 0);
    EXPECT_EQ(draw.ante.value(), 5);
    EXPECT_TRUE(draw.validate());
}

TEST(CliOptionsTest, ExplicitStructureAndAnteOverrideTheVariantDefaults)
{
    const auto config = toConfig(parse({"--variant", "draw", "--ante", "0"}).value());
    EXPECT_EQ(config.ante.value(), 0);

    const auto invalid = toConfig(parse({"--variant", "draw", "--structure", "nolimit"}).value());
    EXPECT_FALSE(invalid.validate());   // Draw supports Fixed-Limit only; the engine rejects the rest
}
