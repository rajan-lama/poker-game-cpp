#include "ActionParser.hpp"

#include <gtest/gtest.h>

using namespace poker::cli;
using poker::domain::ChipAmount;
using poker::engine::ActionKind;

namespace
{
    const ActionKind* actionOf(const ParsedCommand& command)
    {
        const auto* parsed = std::get_if<ParsedAction>(&command);
        return parsed ? &parsed->action : nullptr;
    }
}

TEST(ActionParserTest, SimpleActionsAcceptNamesAndShortcutsInAnyCase)
{
    for (const char* text : {"fold", "FOLD", "f", "  Fold  "})
    {
        const auto parsed = parseCommand(text);
        ASSERT_NE(actionOf(parsed), nullptr) << text;
        EXPECT_TRUE(std::holds_alternative<poker::engine::Fold>(*actionOf(parsed))) << text;
    }
    EXPECT_TRUE(std::holds_alternative<poker::engine::Check>(*actionOf(parseCommand("x"))));
    EXPECT_TRUE(std::holds_alternative<poker::engine::Check>(*actionOf(parseCommand("check"))));
    EXPECT_TRUE(std::holds_alternative<poker::engine::Call>(*actionOf(parseCommand("c"))));
    EXPECT_TRUE(std::holds_alternative<poker::engine::AllIn>(*actionOf(parseCommand("allin"))));
    EXPECT_TRUE(std::holds_alternative<poker::engine::AllIn>(*actionOf(parseCommand("all-in"))));
    EXPECT_TRUE(std::holds_alternative<poker::engine::AllIn>(*actionOf(parseCommand("a"))));
}

TEST(ActionParserTest, BetAndRaiseCarryTheirAmount)
{
    const auto bet = parseCommand("bet 50");
    const auto raise = parseCommand("R   120");

    ASSERT_NE(actionOf(bet), nullptr);
    ASSERT_NE(actionOf(raise), nullptr);
    EXPECT_EQ(std::get<poker::engine::Bet>(*actionOf(bet)).amount, ChipAmount(50));
    EXPECT_EQ(std::get<poker::engine::Raise>(*actionOf(raise)).raiseTo, ChipAmount(120));
}

TEST(ActionParserTest, HelpAndQuit)
{
    EXPECT_TRUE(std::holds_alternative<HelpRequest>(parseCommand("help")));
    EXPECT_TRUE(std::holds_alternative<HelpRequest>(parseCommand("?")));
    EXPECT_TRUE(std::holds_alternative<QuitRequest>(parseCommand("quit")));
    EXPECT_TRUE(std::holds_alternative<QuitRequest>(parseCommand("Q")));
}

TEST(ActionParserTest, EmptyAndUnknownInputIsAnErrorWithAHint)
{
    for (const char* text : {"", "   ", "banana", "foldd", "5"})
    {
        const auto parsed = parseCommand(text);
        const auto* error = std::get_if<ParseError>(&parsed);
        ASSERT_NE(error, nullptr) << "'" << text << "'";
        EXPECT_FALSE(error->message.empty());
    }
}

TEST(ActionParserTest, BadAmountsAreRejected)
{
    for (const char* text : {"bet", "raise", "bet abc", "raise 10.5", "bet -5", "bet 0", "raise 1e3", "bet 50 60",
                             "bet 99999999999999999999", "raise +5"})
    {
        EXPECT_TRUE(std::holds_alternative<ParseError>(parseCommand(text))) << "'" << text << "'";
    }
}

TEST(ActionParserTest, CommandsThatTakeNoAmountRejectOne)
{
    EXPECT_TRUE(std::holds_alternative<ParseError>(parseCommand("fold 5")));
    EXPECT_TRUE(std::holds_alternative<ParseError>(parseCommand("call 10")));
    EXPECT_TRUE(std::holds_alternative<ParseError>(parseCommand("quit now")));
}

TEST(ActionParserTest, DrawCarriesCardPositionsAndStandKeepsTheHand)
{
    const auto draw = parseCommand("Draw 1 3  5");
    ASSERT_TRUE(std::holds_alternative<ParsedDraw>(draw));
    EXPECT_EQ(std::get<ParsedDraw>(draw).positions, (std::vector<std::size_t>{1, 3, 5}));
    EXPECT_EQ(std::get<ParsedDraw>(parseCommand("d 2")).positions, (std::vector<std::size_t>{2}));

    for (const char* text : {"stand", "STAND", "s", "pat"})
    {
        const auto stand = parseCommand(text);
        ASSERT_TRUE(std::holds_alternative<ParsedDraw>(stand)) << text;
        EXPECT_TRUE(std::get<ParsedDraw>(stand).positions.empty()) << text;
    }
}

TEST(ActionParserTest, BadDrawInputIsAnError)
{
    for (const char* text : {"draw", "d", "draw 0", "draw x", "draw 1 -2", "draw 1.5", "draw 1 two", "stand 1", "s 3"})
    {
        EXPECT_TRUE(std::holds_alternative<ParseError>(parseCommand(text))) << text;
    }
}

TEST(ActionParserHistoryTest, ReadsAnOptionalHandNumber)
{
    EXPECT_FALSE(std::get<poker::cli::HistoryRequest>(poker::cli::parseCommand("history")).hand.has_value());
    EXPECT_EQ(std::get<poker::cli::HistoryRequest>(poker::cli::parseCommand("HISTORY 3")).hand, 3U);
    for (const char* bad : {"history 0", "history x", "history 1 2"})
    {
        EXPECT_TRUE(std::holds_alternative<poker::cli::ParseError>(poker::cli::parseCommand(bad))) << bad;
    }
}
