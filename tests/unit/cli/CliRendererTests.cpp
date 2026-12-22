#include "CliRenderer.hpp"

#include "poker/common/SeededRandomProvider.hpp"

#include <gtest/gtest.h>

using namespace poker::cli;
using namespace poker::engine;
using poker::common::SeededRandomProvider;
using poker::domain::ChipAmount;
using poker::domain::PlayerId;

namespace
{
    GameEngine makeEngine()
    {
        std::vector<PlayerRegistration> players{{PlayerId(1), "Ann"}, {PlayerId(2), "Bob"}, {PlayerId(3), "Cy"}};
        return GameEngine::create(poker::domain::GameConfig{}, players, std::make_unique<SeededRandomProvider>(5)).value();
    }

    bool containsLine(const std::vector<std::string>& lines, const std::string& text)
    {
        for (const auto& line : lines)
        {
            if (line.find(text) != std::string::npos) { return true; }
        }
        return false;
    }

    /// Returned by value: looping over a member of the temporary `playerView(...).value()` would dangle.
    std::vector<poker::domain::Card> holeCardsOf(const GameEngine& engine, std::uint32_t player)
    {
        return engine.playerView(PlayerId(player)).value().holeCards;
    }

    GameEngine::Events one(EventData data) { return {GameEvent::publicEvent(std::move(data))}; }
}

TEST(CliRendererTest, NarratesPlayerActionsWithNames)
{
    GameEngine engine = makeEngine();
    const CliRenderer renderer(engine.publicView());

    EXPECT_TRUE(containsLine(renderer.narrate(one(PlayerActed{PlayerId(1), Fold{}, ChipAmount(0), false})), "Ann folds."));
    EXPECT_TRUE(containsLine(renderer.narrate(one(PlayerActed{PlayerId(2), Check{}, ChipAmount(0), false})), "Bob checks."));
    EXPECT_TRUE(containsLine(renderer.narrate(one(PlayerActed{PlayerId(3), Call{}, ChipAmount(20), false})), "Cy calls 20."));
    EXPECT_TRUE(containsLine(renderer.narrate(one(PlayerActed{PlayerId(1), Bet{ChipAmount(50)}, ChipAmount(50), false})), "Ann bets 50."));
    EXPECT_TRUE(containsLine(renderer.narrate(one(PlayerActed{PlayerId(2), Raise{ChipAmount(120)}, ChipAmount(120), false})), "Bob raises to 120."));
    EXPECT_TRUE(containsLine(renderer.narrate(one(PlayerActed{PlayerId(3), AllIn{}, ChipAmount(300), true})), "Cy goes all-in (300 more)."));
}

TEST(CliRendererTest, NarratesPotsReturnsAndEliminations)
{
    GameEngine engine = makeEngine();
    const CliRenderer renderer(engine.publicView());

    EXPECT_TRUE(containsLine(renderer.narrate(one(PotAwarded{0, PlayerId(1), ChipAmount(90)})), "Ann wins 90 from the main pot."));
    EXPECT_TRUE(containsLine(renderer.narrate(one(PotAwarded{2, PlayerId(2), ChipAmount(40)})), "Bob wins 40 from side pot 2."));
    EXPECT_TRUE(containsLine(renderer.narrate(one(UncalledBetReturned{PlayerId(3), ChipAmount(25)})), "25 uncalled chips returned to Cy."));
    EXPECT_TRUE(containsLine(renderer.narrate(one(PlayerEliminated{PlayerId(2)})), "Bob is out of chips"));
}

TEST(CliRendererTest, LabelsTheStreetFromThePhaseChange)
{
    GameEngine engine = makeEngine();
    const CliRenderer renderer(engine.publicView());
    GameEngine::Events events{GameEvent::publicEvent(PhaseChanged{GamePhase::PreFlop, GamePhase::Flop}),
                              GameEvent::publicEvent(CommunityCardsRevealed{{poker::domain::Card(poker::domain::Suit::Spades, poker::domain::Rank::Ace)}})};

    EXPECT_TRUE(containsLine(renderer.narrate(events), "Flop: As"));
}

TEST(CliRendererTest, PrivateEventsAreNeverNarrated)
{
    GameEngine engine = makeEngine();
    const CliRenderer renderer(engine.publicView());
    const auto started = engine.startHand().value();

    const auto lines = renderer.narrate(started);

    for (std::uint32_t p = 1; p <= 3; ++p)
    {
        for (const auto& card : holeCardsOf(engine, p))
        {
            EXPECT_FALSE(containsLine(lines, card.toString())) << "a hole card leaked into the narration";
        }
    }
    EXPECT_TRUE(containsLine(lines, "Ann posts the small blind") || containsLine(lines, "Bob posts the small blind"));
}

TEST(CliRendererTest, TheTableScreenShowsPotBetsAndStatusButNoHoleCards)
{
    GameEngine engine = makeEngine();
    const CliRenderer renderer(engine.publicView());
    ASSERT_TRUE(engine.startHand());

    const auto screen = renderer.tableScreen(engine.publicView());

    EXPECT_NE(screen.find("Pot: 15"), std::string::npos);
    EXPECT_NE(screen.find("Bet to match: 10"), std::string::npos);
    EXPECT_NE(screen.find("small blind"), std::string::npos);
    EXPECT_NE(screen.find("big blind"), std::string::npos);
    EXPECT_NE(screen.find("> Ann"), std::string::npos);   // the player to act is marked
    for (std::uint32_t p = 1; p <= 3; ++p)
    {
        for (const auto& card : holeCardsOf(engine, p))
        {
            EXPECT_EQ(screen.find(card.toString()), std::string::npos) << "hole card in the public table";
        }
    }
}

TEST(CliRendererTest, ThePrivateSectionListsOnlyTheViewersCardsAndLegalMoves)
{
    GameEngine engine = makeEngine();
    const CliRenderer renderer(engine.publicView());
    ASSERT_TRUE(engine.startHand());

    const auto text = renderer.privateSection(engine.playerView(PlayerId(1)).value());

    const auto cards = holeCardsOf(engine, 1);
    EXPECT_NE(text.find("Your cards: " + cards[0].toString() + " " + cards[1].toString()), std::string::npos);
    EXPECT_NE(text.find("fold"), std::string::npos);
    EXPECT_NE(text.find("call 10"), std::string::npos);
    EXPECT_NE(text.find("raise 20-1000"), std::string::npos);
    EXPECT_NE(text.find("allin (1000 total)"), std::string::npos);
    EXPECT_EQ(text.find("check"), std::string::npos);   // a bet is owed
    for (const auto& card : holeCardsOf(engine, 2))
    {
        EXPECT_EQ(text.find(card.toString()), std::string::npos);
    }
}

TEST(CliRendererTest, EveryActionErrorHasAMessage)
{
    for (const auto error : {ActionError::NoActiveRound, ActionError::UnknownPlayer, ActionError::InvalidSeat,
                             ActionError::PlayerCannotAct, ActionError::NotPlayersTurn, ActionError::CannotCheck,
                             ActionError::NothingToCall, ActionError::BetNotAllowed, ActionError::NothingToRaise,
                             ActionError::InvalidAmount, ActionError::InsufficientChips, ActionError::BelowMinimum,
                             ActionError::AboveMaximum, ActionError::BettingNotReopened, ActionError::RaiseCapReached})
    {
        EXPECT_FALSE(CliRenderer::describe(error).empty());
    }
}

TEST(CliRendererDrawTest, NarratesHowManyCardsWereDrawnButNeverWhichOrWhat)
{
    std::vector<PlayerRegistration> players{{PlayerId(1), "Ann"}, {PlayerId(2), "Bob"}};
    auto engine = GameEngine::create(poker::domain::GameConfig::defaultsFor(poker::domain::GameVariant::FiveCardDraw), players,
                                     std::make_unique<poker::common::SeededRandomProvider>(3))
                      .value();
    CliRenderer renderer(engine.publicView());
    ASSERT_TRUE(engine.startHand());
    ASSERT_TRUE(engine.processAction({PlayerId(2), poker::engine::Check{}}));
    ASSERT_TRUE(engine.processAction({PlayerId(1), poker::engine::Check{}}));
    const auto before = engine.playerView(PlayerId(2)).value().holeCards;

    const auto events = engine.processDraw(PlayerId(2), {before[0], before[1]}).value();
    const auto lines = renderer.narrate(events);

    ASSERT_EQ(lines.size(), 1U);
    EXPECT_EQ(lines[0], "Bob draws 2 cards.");
    const auto after = engine.playerView(PlayerId(2)).value().holeCards;
    for (const auto& line : lines)
    {
        EXPECT_EQ(line.find(before[0].toString()), std::string::npos);
        for (const auto& card : after) { EXPECT_EQ(line.find(card.toString()), std::string::npos); }
    }
    EXPECT_EQ(renderer.narrate(engine.processDraw(PlayerId(1), {}).value()).at(0), "Ann stands pat.");
}
