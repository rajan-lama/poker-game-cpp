#include "CliApplication.hpp"
#include "CliOptions.hpp"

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
            const auto view = engine_.playerView(*current).value();
            if (view.maxDiscards) { return std::string("stand"); }
            return std::string(view.legalActions && view.legalActions->canCheck ? "check" : "call");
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

    GameEngine makeDrawEngine(std::uint64_t seed, std::size_t players = 3)
    {
        std::vector<PlayerRegistration> registrations;
        for (std::uint32_t i = 1; i <= players; ++i) { registrations.push_back({PlayerId(i), "Player " + std::to_string(i)}); }
        return GameEngine::create(poker::domain::GameConfig::defaultsFor(poker::domain::GameVariant::FiveCardDraw),
                                  registrations, std::make_unique<SeededRandomProvider>(seed))
            .value();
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

// ---------------------------------------------------------------- Five-Card Draw

TEST(CliDrawTest, APassiveDrawHandRunsFromAnteToShowdown)
{
    GameEngine engine = makeDrawEngine(5);
    ScriptedInput input(engine);

    const std::string output = runGame(engine, input);

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_NE(output.find("posts the ante"), std::string::npos);
    EXPECT_NE(output.find("--- The draw ---"), std::string::npos);
    EXPECT_NE(output.find("stands pat"), std::string::npos);
    EXPECT_NE(output.find("Showdown:"), std::string::npos);
    EXPECT_EQ(output.find("small blind"), std::string::npos);
    EXPECT_EQ(totalChips(engine), 3000);
}

TEST(CliDrawTest, TheDrawerSeesNumberedCardsAndTheDrawCommandExchangesThem)
{
    GameEngine engine = makeDrawEngine(5);
    // Player 2 acts and draws first (left of the dealer); everyone checks, then player 2 draws cards 1 and 5.
    ScriptedInput input(engine, {"check", "check", "check", "draw 1 5"});

    const std::string output = runGame(engine, input);

    EXPECT_NE(output.find("1:"), std::string::npos);
    EXPECT_NE(output.find("5:"), std::string::npos);
    EXPECT_NE(output.find("draw N N"), std::string::npos);
    EXPECT_NE(output.find("Player 2 draws 2 cards."), std::string::npos);
    EXPECT_NE(output.find("stands pat"), std::string::npos);   // the others
    EXPECT_EQ(totalChips(engine), 3000);
}

TEST(CliDrawTest, BadDrawCommandsExplainThemselvesAndAskAgain)
{
    GameEngine engine = makeDrawEngine(5);
    ScriptedInput input(engine, {"draw 1", "check", "check", "check",   // 'draw' during betting is refused
                                 "draw 9", "draw 1 1", "draw 1 2 3 4", "check", "bet 10", "draw", "stand"});

    const std::string output = runGame(engine, input);

    EXPECT_NE(output.find("There is no draw now"), std::string::npos);
    EXPECT_NE(output.find("There is no card 9"), std::string::npos);
    EXPECT_NE(output.find("named the same card twice"), std::string::npos);
    EXPECT_NE(output.find("more cards than you may exchange"), std::string::npos);
    EXPECT_NE(output.find("It is time to draw"), std::string::npos);
    EXPECT_NE(output.find("'draw' needs the card positions"), std::string::npos);
    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(totalChips(engine), 3000);
}

// Heads-up: player 2 draws three cards, then player 1 takes a turn. Hands become public only at showdown, so no
// screen before the final result screen may contain a "Showdown:" reveal. (Replacement cards are private events;
// CliRendererDrawTest covers that the narration never names them.)
TEST(CliDrawTest, HandsAreOnlyRevealedOnTheFinalScreen)
{
    GameEngine engine = makeDrawEngine(8, 2);
    ScriptedInput input(engine, {"check", "check", "draw 1 2 3"});
    std::ostringstream out;
    CliApplication app(engine, input, out, true);
    EXPECT_EQ(app.run(), 0);

    const auto screens = splitScreens(out.str());
    ASSERT_GE(screens.size(), 4U);
    EXPECT_NE(screens.back().find("Showdown:"), std::string::npos);
    for (std::size_t i = 0; i + 1 < screens.size(); ++i)
    {
        EXPECT_EQ(screens[i].find("Showdown:"), std::string::npos);
    }
}

TEST(CliApplicationTest, HistoryShowsAnEarlierHandWithoutChangingTheGame)
{
    GameEngine engine = makeEngine(11);
    ScriptedInput input(engine, {"fold", "fold", "history 1", "history 7", "history"});
    input.moreHands = 1;
    std::ostringstream out;
    CliApplication(engine, input, out, false).run();

    const std::string text = out.str();
    EXPECT_NE(text.find("--- Hand 1 ---"), std::string::npos);
    EXPECT_NE(text.find("--- Hand 2 ---"), std::string::npos);
    EXPECT_NE(text.find("There is no hand 7 yet; this is hand 2."), std::string::npos);
    ASSERT_GE(input.potAtCommand.size(), 6U);
    EXPECT_EQ(input.potAtCommand[2], input.potAtCommand[5]);
}

TEST(CliApplicationTest, OneHumanPlaysBotsWithoutHandoversOrSeeingTheirCards)
{
    GameEngine engine = makeEngine(21);
    ScriptedInput input(engine);
    input.moreHands = 2;
    std::ostringstream out;
    EXPECT_EQ(CliApplication(engine, input, out, false, {PlayerId(2), PlayerId(3)}).run(), 0);

    EXPECT_TRUE(input.handovers.empty());
    EXPECT_GE(engine.publicView().handNumber, 1U);
    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(out.str().find("Pass the device to"), std::string::npos);
}

TEST(CliOptionsBotTest, AtLeastOnePlayerStaysHuman)
{
    EXPECT_EQ(parseOptions({"--players", "3", "--bots", "2"}).value().bots, 2U);
    EXPECT_FALSE(parseOptions({"--players", "3", "--bots", "3"}));
    EXPECT_FALSE(parseOptions({"--bots", "x"}));
}
