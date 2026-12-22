// Randomized session simulation. Every seed is recorded in the failure message so a
// failing game can be replayed exactly (TESTING_STRATEGY.md §14).

#include "poker/common/SeededRandomProvider.hpp"
#include "poker/engine/GameEngine.hpp"
#include "poker/engine/PhaseTransitions.hpp"

#include "RandomMove.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <string>

using namespace poker::engine;
using poker::common::SeededRandomProvider;
using poker::domain::BettingStructure;
using poker::domain::Card;
using poker::domain::ChipAmount;
using poker::domain::GameConfig;
using poker::domain::GameVariant;
using poker::domain::HandStatus;
using poker::domain::PlayerId;
using poker::domain::SeatStatus;

namespace
{
    std::size_t expectedBoardSize(GamePhase phase)
    {
        switch (phase)
        {
        case GamePhase::PreFlop: return 0;
        case GamePhase::Flop: return 3;
        case GamePhase::Turn: return 4;
        default: return 5;
        }
    }

    void checkInvariants(const GameEngine& engine, std::size_t cardsPerPlayer, std::int64_t expectedChips,
                         const std::string& context)
    {
        SCOPED_TRACE(context);
        const auto view = engine.publicView();

        std::int64_t chips = view.pot.value();
        std::int64_t contributed = 0;
        for (const auto& player : view.players)
        {
            chips += player.chips.value();
            contributed += player.handContribution.value();
            ASSERT_GE(player.chips.value(), 0);
        }
        ASSERT_EQ(chips, expectedChips) << "chip conservation (stacks + pot)";
        ASSERT_EQ(contributed, view.pot.value()) << "the pot equals the contributions";

        std::set<std::string> cards;
        std::size_t total = 0;
        for (const auto& player : view.players)
        {
            const auto personal = engine.playerView(player.id).value().holeCards;
            ASSERT_TRUE(personal.size() == cardsPerPlayer || personal.empty());
            for (const Card& card : personal) { cards.insert(card.toString()); ++total; }
            if (player.seatStatus == SeatStatus::Eliminated) { ASSERT_EQ(player.chips.value(), 0); }
        }
        for (const Card& card : view.communityCards) { cards.insert(card.toString()); ++total; }
        ASSERT_EQ(cards.size(), total) << "duplicate card";

        if (view.phase == GamePhase::Completed)
        {
            ASSERT_EQ(view.pot.value(), 0) << "a completed hand has paid out its pot";
            ASSERT_FALSE(view.currentPlayer.has_value());
            return;
        }
        // Between actions a hand is always waiting for a player.
        ASSERT_TRUE(view.currentPlayer.has_value());
        ASSERT_TRUE(PhaseTransitions::isBettingPhase(view.phase));
        ASSERT_EQ(view.communityCards.size(), expectedBoardSize(view.phase)) << "board size for the phase";
        const auto it = std::find_if(view.players.begin(), view.players.end(),
                                     [&](const auto& p) { return p.id == *view.currentPlayer; });
        ASSERT_NE(it, view.players.end());
        ASSERT_EQ(it->handStatus, HandStatus::Active) << "only an active player may be asked to act";
        ASSERT_TRUE(engine.playerView(*view.currentPlayer).value().legalActions.has_value());
        for (const auto& player : view.players) { ASSERT_FALSE(player.revealedCards.has_value()); }
    }

    void checkEvents(const GameEngine::Events& events, GameVariant variant, const std::string& context)
    {
        for (const GameEvent& event : events)
        {
            if (const auto* change = std::get_if<PhaseChanged>(&event.data))
            {
                ASSERT_TRUE(PhaseTransitions::isValidTransition(variant, change->from, change->to))
                    << context << ": " << phaseName(change->from) << " -> " << phaseName(change->to);
            }
            if (std::holds_alternative<PrivateCardsDealt>(event.data)) { ASSERT_FALSE(event.isPublic()) << context; }
        }
    }
}

TEST(EngineSimulationTest, RandomSessionsKeepEveryInvariant)
{
    constexpr std::uint64_t FIRST_SEED = 1;
    constexpr std::uint64_t LAST_SEED = 300;
    std::size_t eliminations = 0;
    std::size_t showdowns = 0;

    for (std::uint64_t seed = FIRST_SEED; seed <= LAST_SEED; ++seed)
    {
        SeededRandomProvider chooser(seed * 7919);   // drives the simulated players' choices
        const std::size_t players = 2 + chooser.nextBelow(8);   // 2..9
        const GameVariant variant = chooser.nextBelow(2) == 0 ? GameVariant::TexasHoldem : GameVariant::Omaha;
        const std::size_t cardsPerPlayer = variant == GameVariant::Omaha ? 4 : 2;
        GameConfig config = GameConfig::defaultsFor(variant);
        config.bettingStructure = static_cast<BettingStructure>(chooser.nextBelow(3));
        config.startingChips = ChipAmount(static_cast<std::int64_t>(100 + chooser.nextBelow(900)));
        config.ante = ChipAmount(chooser.nextBelow(3) == 0 ? 2 : 0);
        const std::string context = "seed=" + std::to_string(seed) + " players=" + std::to_string(players) +
                                    (variant == GameVariant::Omaha ? " Omaha" : " Hold'em") +
                                    " structure=" + std::to_string(static_cast<int>(config.bettingStructure));

        std::vector<PlayerRegistration> registrations;
        for (std::size_t i = 1; i <= players; ++i)
        {
            registrations.push_back({PlayerId(static_cast<std::uint32_t>(i)), "P" + std::to_string(i)});
        }
        auto created = GameEngine::create(config, registrations, std::make_unique<SeededRandomProvider>(seed));
        ASSERT_TRUE(created) << context;
        GameEngine engine = std::move(created).value();
        const std::int64_t chips = static_cast<std::int64_t>(players) * config.startingChips.value();

        for (int hand = 0; hand < 40 && !engine.isSessionOver(); ++hand)
        {
            auto started = engine.startHand();
            ASSERT_TRUE(started) << context;
            checkEvents(started.value(), variant, context);
            ASSERT_NO_FATAL_FAILURE(checkInvariants(engine, cardsPerPlayer, chips, context));

            int guard = 0;
            while (engine.phase() != GamePhase::Completed)
            {
                ASSERT_LT(++guard, 300) << context << ": hand does not terminate";
                const PlayerId actor = *engine.currentPlayer();
                const auto legal = engine.playerView(actor).value().legalActions;
                ASSERT_TRUE(legal.has_value()) << context;

                auto result = engine.processAction({actor, poker::testing::chooseRandomMove(*legal, chooser)});
                ASSERT_TRUE(result) << context << ": a legal move was rejected, error " << static_cast<int>(result.error());
                checkEvents(result.value(), variant, context);
                for (const GameEvent& event : result.value())
                {
                    if (std::holds_alternative<PlayerEliminated>(event.data)) { ++eliminations; }
                    if (std::holds_alternative<ShowdownStarted>(event.data)) { ++showdowns; }
                }
                ASSERT_NO_FATAL_FAILURE(checkInvariants(engine, cardsPerPlayer, chips, context));
            }
        }
    }
    // The run must actually exercise busting and showdowns, or it proves little.
    EXPECT_GT(eliminations, 20U);
    EXPECT_GT(showdowns, 200U);
}

TEST(EngineSimulationTest, RejectedOperationsNeverChangeState)
{
    for (std::uint64_t seed = 1; seed <= 50; ++seed)
    {
        const std::string context = "seed=" + std::to_string(seed);
        std::vector<PlayerRegistration> registrations;
        for (std::uint32_t i = 1; i <= 5; ++i) { registrations.push_back({PlayerId(i), "P" + std::to_string(i)}); }
        GameEngine engine = GameEngine::create(GameConfig{}, registrations, std::make_unique<SeededRandomProvider>(seed)).value();
        ASSERT_TRUE(engine.startHand()) << context;

        const auto before = engine.publicView();
        const auto actor = *engine.currentPlayer();
        const PlayerId other(actor.value() % 5 + 1);

        EXPECT_FALSE(engine.processAction({other, Fold{}}));                    // out of turn
        EXPECT_FALSE(engine.processAction({PlayerId(99), Fold{}}));             // unknown
        EXPECT_FALSE(engine.processAction({actor, Check{}}));                   // a wager is owed
        EXPECT_FALSE(engine.processAction({actor, Raise{ChipAmount(11)}}));     // below the minimum raise
        EXPECT_FALSE(engine.startHand());                                       // already running

        const auto after = engine.publicView();
        EXPECT_EQ(after.phase, before.phase) << context;
        EXPECT_EQ(after.handNumber, before.handNumber) << context;
        EXPECT_EQ(after.currentPlayer, before.currentPlayer) << context;
        EXPECT_EQ(after.pot, before.pot) << context;
        for (std::size_t i = 0; i < after.players.size(); ++i)
        {
            EXPECT_EQ(after.players[i].handStatus, before.players[i].handStatus) << context;
            EXPECT_EQ(after.players[i].chips, before.players[i].chips) << context;
        }
    }
}
