#include "CliApplication.hpp"

#include "poker/common/SeededRandomProvider.hpp"

#include <gtest/gtest.h>

#include <deque>
#include <set>
#include <sstream>

using namespace poker::cli;
using namespace poker::engine;
using poker::common::SeededRandomProvider;
using poker::domain::PlayerId;

namespace
{
    const std::string CLEAR = "\x1b[2J";

    /// Plays from a queue of explicit commands, then passively (check, else call).
    /// It records what the application asked and what the engine looked like at each request.
    class ScriptedInput final : public IPlayerInput
    {
    public:
        ScriptedInput(GameEngine& engine, std::deque<std::string> commands = {}) : engine_(engine), commands_(std::move(commands)) {}

        bool confirmHandover(const std::string& name) override
        {
            handovers.push_back(name);
            return acceptHandovers;
        }

        std::optional<std::string> readCommand(const std::string&) override
        {
            potAtCommand.push_back(engine_.publicView().pot.value());
            ++commandRequests;
            if (endOfInputAfter && commandRequests > *endOfInputAfter) { return std::nullopt; }
            if (!commands_.empty())
            {
                std::string next = commands_.front();
                commands_.pop_front();
                return next;
            }
            const auto current = engine_.currentPlayer();
            const auto legal = engine_.playerView(*current).value().legalActions;
            return std::string(legal && legal->canCheck ? "check" : "call");
        }

        bool confirmNextHand() override { return moreHands-- > 0; }

        std::vector<std::string> handovers;
        std::vector<std::int64_t> potAtCommand;
        bool acceptHandovers = true;
        int moreHands = 0;   ///< How many more hands to agree to deal.
        std::optional<std::size_t> endOfInputAfter;

    private:
        GameEngine& engine_;
        std::deque<std::string> commands_;
        std::size_t commandRequests = 0;
    };

    GameEngine makeEngine(std::uint64_t seed, std::size_t players = 3, std::int64_t chips = 1000)
    {
        std::vector<PlayerRegistration> registrations;
        for (std::uint32_t i = 1; i <= players; ++i) { registrations.push_back({PlayerId(i), "Player " + std::to_string(i)}); }
        poker::domain::GameConfig config;
        config.startingChips = poker::domain::ChipAmount(chips);
        return GameEngine::create(config, registrations, std::make_unique<SeededRandomProvider>(seed)).value();
    }

    std::vector<std::string> splitScreens(const std::string& text)
    {
        std::vector<std::string> screens;
        std::size_t start = 0;
        for (std::size_t at = text.find(CLEAR); at != std::string::npos; at = text.find(CLEAR, start))
        {
            screens.push_back(text.substr(start, at - start));
            start = at + CLEAR.size();
        }
        screens.push_back(text.substr(start));
        return screens;
    }

    std::set<std::string> wordsOf(const std::string& text)
    {
        std::set<std::string> words;
        std::string current;
        for (const char c : text)
        {
            if (std::isalnum(static_cast<unsigned char>(c))) { current.push_back(c); }
            else if (!current.empty()) { words.insert(current); current.clear(); }
        }
        if (!current.empty()) { words.insert(current); }
        return words;
    }

    std::string runGame(GameEngine& engine, ScriptedInput& input, bool clear = true)
    {
        std::ostringstream out;
        CliApplication app(engine, input, out, clear);
        EXPECT_EQ(app.run(), 0);
        return out.str();
    }

    /// Returned by value: looping over a member of the temporary `playerView(...).value()` would dangle.
    std::vector<poker::domain::Card> holeCardsOf(const GameEngine& engine, std::uint32_t player)
    {
        return engine.playerView(PlayerId(player)).value().holeCards;
    }

    std::int64_t totalChips(const GameEngine& engine)
    {
        std::int64_t total = 0;
        for (const auto& p : engine.publicView().players) { total += p.chips.value(); }
        return total;
    }
}

TEST(CliApplicationTest, PlaysAWholeHandAndShowsTheResult)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine);

    const std::string output = runGame(engine, input);

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_NE(output.find("=== Hand 1 complete ==="), std::string::npos);
    EXPECT_NE(output.find("Showdown:"), std::string::npos);
    EXPECT_NE(output.find("Chip counts:"), std::string::npos);
    EXPECT_NE(output.find("wins"), std::string::npos);
    EXPECT_EQ(totalChips(engine), 3000);
}

TEST(CliApplicationTest, TheFirstHandoverIsToTheFirstPlayerToAct)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine);

    runGame(engine, input);

    ASSERT_FALSE(input.handovers.empty());
    EXPECT_EQ(input.handovers.front(), "Player 1");   // three-handed: the dealer acts first pre-flop
}

TEST(CliApplicationTest, EveryTurnScreenShowsOnlyTheCardsOfThePlayerWhoWasHandedTheDevice)
{
    for (const std::uint64_t seed : {3ULL, 11ULL, 29ULL})
    {
        GameEngine engine = makeEngine(seed, 4);
        ScriptedInput input(engine);
        const std::string output = runGame(engine, input);
        const auto screens = splitScreens(output);

        std::size_t turnScreens = 0;
        for (std::size_t i = 1; i < screens.size(); ++i)
        {
            if (screens[i].find("Your cards:") == std::string::npos) { continue; }
            ++turnScreens;

            // The screen before a turn is the hand-over prompt, which must not contain private data.
            const std::string& prompt = screens[i - 1];
            ASSERT_NE(prompt.find("Pass the device to "), std::string::npos) << "seed " << seed;
            EXPECT_EQ(prompt.find("Your cards:"), std::string::npos);

            const auto words = wordsOf(screens[i]);
            std::string viewerName;
            for (std::uint32_t p = 1; p <= 4; ++p)
            {
                if (prompt.find("Pass the device to Player " + std::to_string(p) + ".") != std::string::npos)
                {
                    viewerName = "Player " + std::to_string(p);
                }
            }
            ASSERT_FALSE(viewerName.empty());
            for (std::uint32_t p = 1; p <= 4; ++p)
            {
                const bool isViewer = ("Player " + std::to_string(p)) == viewerName;
                for (const auto& card : holeCardsOf(engine, p))
                {
                    EXPECT_EQ(words.count(card.toString()) == 1, isViewer)
                        << "seed " << seed << ": " << card.toString() << " of Player " << p << " on " << viewerName << "'s screen";
                }
            }
        }
        EXPECT_GE(turnScreens, 8U) << "the hand should have several turns";
    }
}

TEST(CliApplicationTest, InvalidInputIsExplainedAndNeverChangesTheGame)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine, {"banana", "raise", "raise abc", "check", "bet 50", "raise 11", "raise 99999", ""});

    const std::string output = runGame(engine, input);

    EXPECT_NE(output.find("Unknown command 'banana'"), std::string::npos);
    EXPECT_NE(output.find("'raise' needs one amount"), std::string::npos);
    EXPECT_NE(output.find("'abc' is not a valid amount"), std::string::npos);
    EXPECT_NE(output.find("cannot check"), std::string::npos);
    EXPECT_NE(output.find("already bet"), std::string::npos);
    EXPECT_NE(output.find("below the minimum"), std::string::npos);
    EXPECT_NE(output.find("not have enough chips"), std::string::npos);
    EXPECT_NE(output.find("Type a command"), std::string::npos);   // the empty line
    // The first eight requests all saw the untouched pot (blinds only); play then continued normally.
    ASSERT_GT(input.potAtCommand.size(), 8U);
    for (std::size_t i = 0; i < 8; ++i) { EXPECT_EQ(input.potAtCommand[i], 15) << "request " << i; }
    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(totalChips(engine), 3000);
}

TEST(CliApplicationTest, HelpListsTheCommandsWithoutActing)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine, {"help"});

    const std::string output = runGame(engine, input);

    EXPECT_NE(output.find("Commands:"), std::string::npos);
    EXPECT_NE(output.find("raise N (r N)"), std::string::npos);
    EXPECT_EQ(input.potAtCommand[0], input.potAtCommand[1]);
}

TEST(CliApplicationTest, QuitEndsTheGameImmediately)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine, {"quit"});

    const std::string output = runGame(engine, input);

    EXPECT_NE(output.find("Goodbye"), std::string::npos);
    EXPECT_EQ(engine.phase(), GamePhase::PreFlop);
}

TEST(CliApplicationTest, EndOfInputEndsTheGameWithoutLooping)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine);
    input.endOfInputAfter = 2;

    const std::string output = runGame(engine, input);

    EXPECT_NE(output.find("Goodbye"), std::string::npos);
    EXPECT_NE(engine.phase(), GamePhase::Completed);
}

TEST(CliApplicationTest, DecliningTheHandoverShowsNoCards)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine);
    input.acceptHandovers = false;

    const std::string output = runGame(engine, input);

    EXPECT_EQ(output.find("Your cards:"), std::string::npos);
    EXPECT_NE(output.find("Goodbye"), std::string::npos);
}

TEST(CliApplicationTest, AHandWonByFoldingRevealsNoCards)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine, {"fold", "fold"});

    const std::string output = runGame(engine, input);

    EXPECT_NE(output.find("Everyone else folded. Player 3 takes the pot."), std::string::npos);
    EXPECT_EQ(output.find("Showdown:"), std::string::npos);
    const auto screens = splitScreens(output);
    const auto words = wordsOf(screens.back());
    for (std::uint32_t p = 1; p <= 3; ++p)
    {
        for (const auto& card : holeCardsOf(engine, p))
        {
            EXPECT_EQ(words.count(card.toString()), 0U) << "a folded-out hand must not reveal " << card.toString();
        }
    }
}

TEST(CliApplicationTest, TheGameEndsWhenOnePlayerHasAllTheChips)
{
    bool sawWinner = false;
    for (std::uint64_t seed = 1; seed <= 40 && !sawWinner; ++seed)
    {
        GameEngine engine = makeEngine(seed, 2);
        ScriptedInput input(engine, {"allin", "call"});

        const std::string output = runGame(engine, input);

        if (output.find("wins the game with 2000 chips") != std::string::npos)
        {
            sawWinner = true;
            EXPECT_NE(output.find("(eliminated)"), std::string::npos);
            EXPECT_TRUE(engine.isSessionOver());
        }
    }
    EXPECT_TRUE(sawWinner);
}

TEST(CliApplicationTest, NoClearModeUsesASeparatorInsteadOfEscapeCodes)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine);

    const std::string output = runGame(engine, input, false);

    EXPECT_EQ(output.find("\x1b"), std::string::npos);
    EXPECT_NE(output.find("----------------"), std::string::npos);
}

TEST(CliApplicationTest, PlayersSeeTheLastPlayersActionOnTheirScreen)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine, {"raise 40"});

    const std::string output = runGame(engine, input);
    const auto screens = splitScreens(output);

    bool found = false;
    for (const auto& screen : screens)
    {
        if (screen.find("Your cards:") != std::string::npos && screen.find("Player 1 raises to 40.") != std::string::npos)
        {
            found = true;
        }
    }
    EXPECT_TRUE(found);
}

TEST(CliApplicationTest, ANewHandAlwaysStartsWithAHandoverEvenForTheSamePlayer)
{
    // Hand 1: Player 1 and Player 2 fold, so Player 2 acts last. The button then moves,
    // and Player 2 is also first to act in hand 2: the device must still be handed over.
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine, {"fold", "fold", "fold", "fold"});
    input.moreHands = 1;

    const std::string output = runGame(engine, input);

    EXPECT_EQ(engine.handNumber(), 2U);
    EXPECT_EQ(input.handovers, (std::vector<std::string>{"Player 1", "Player 2", "Player 2", "Player 3"}));
    EXPECT_NE(output.find("=== Hand 2 complete ==="), std::string::npos);
}
