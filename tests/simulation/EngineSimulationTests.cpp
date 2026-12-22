// Randomized lifecycle simulation. Every seed is recorded in the failure message so a
// failing game can be replayed exactly (TESTING_STRATEGY.md §14).

#include "poker/common/SeededRandomProvider.hpp"
#include "poker/engine/GameEngine.hpp"
#include "poker/engine/PhaseTransitions.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <string>

using namespace poker::engine;
using poker::common::SeededRandomProvider;
using poker::domain::Card;
using poker::domain::GameConfig;
using poker::domain::GameVariant;
using poker::domain::HandStatus;
using poker::domain::PlayerId;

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

    void checkInvariants(const GameEngine& engine, std::size_t players, std::size_t cardsPerPlayer,
                         std::int64_t expectedChips, const std::string& context)
    {
        SCOPED_TRACE(context);
        const auto view = engine.publicView();

        std::int64_t chips = 0;
        for (const auto& player : view.players) { chips += player.chips.value(); }
        ASSERT_EQ(chips, expectedChips) << "chip conservation";

        std::set<std::string> cards;
        std::size_t total = 0;
        std::size_t contenders = 0;
        for (const auto& player : view.players)
        {
            const auto personal = engine.playerView(player.id).value().holeCards;
            ASSERT_EQ(personal.size(), cardsPerPlayer);
            for (const Card& card : personal) { cards.insert(card.toString()); ++total; }
            if (player.handStatus != HandStatus::Folded) { ++contenders; }
        }
        for (const Card& card : view.communityCards) { cards.insert(card.toString()); ++total; }
        ASSERT_EQ(cards.size(), total) << "duplicate card";
        ASSERT_LE(view.communityCards.size(), 5U);

        ASSERT_EQ(view.players.size(), players);
        if (contenders >= 2 && view.phase != GamePhase::Completed)
        {
            ASSERT_EQ(view.communityCards.size(), expectedBoardSize(view.phase)) << "board size for phase";
        }
        if (view.currentPlayer)
        {
            const auto it = std::find_if(view.players.begin(), view.players.end(),
                                         [&](const auto& p) { return p.id == *view.currentPlayer; });
            ASSERT_NE(it, view.players.end());
            ASSERT_EQ(it->handStatus, HandStatus::Active) << "only an active player may be asked to act";
            ASSERT_TRUE(PhaseTransitions::isBettingPhase(view.phase));
        }
        if (view.phase != GamePhase::Showdown && view.phase != GamePhase::Settlement &&
            view.phase != GamePhase::Completed)
        {
            for (const auto& player : view.players) { ASSERT_FALSE(player.revealedCards.has_value()); }
        }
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
        }
    }
}

TEST(EngineSimulationTest, RandomHandsKeepEveryInvariant)
{
    constexpr std::uint64_t FIRST_SEED = 1;
    constexpr std::uint64_t LAST_SEED = 400;

    for (std::uint64_t seed = FIRST_SEED; seed <= LAST_SEED; ++seed)
    {
        SeededRandomProvider chooser(seed * 7919);   // drives the simulated players' choices
        const std::size_t players = 2 + chooser.nextBelow(8);   // 2..9
        const GameVariant variant = chooser.nextBelow(2) == 0 ? GameVariant::TexasHoldem : GameVariant::Omaha;
        const std::size_t cardsPerPlayer = variant == GameVariant::Omaha ? 4 : 2;
        const std::string context = "seed=" + std::to_string(seed) + " players=" + std::to_string(players) +
                                    (variant == GameVariant::Omaha ? " Omaha" : " Hold'em");

        GameConfig config = GameConfig::defaultsFor(variant);
        std::vector<PlayerRegistration> registrations;
        for (std::size_t i = 1; i <= players; ++i)
        {
            registrations.push_back({PlayerId(static_cast<std::uint32_t>(i)), "P" + std::to_string(i)});
        }
        auto created = GameEngine::create(config, registrations, std::make_unique<SeededRandomProvider>(seed));
        ASSERT_TRUE(created) << context;
        GameEngine engine = std::move(created).value();
        const std::int64_t chips = static_cast<std::int64_t>(players) * config.startingChips.value();

        for (int hand = 0; hand < 4; ++hand)
        {
            auto started = engine.startHand();
            ASSERT_TRUE(started) << context;
            checkEvents(started.value(), variant, context);
            checkInvariants(engine, players, cardsPerPlayer, chips, context);

            int guard = 0;
            while (engine.phase() != GamePhase::Completed)
            {
                ASSERT_LT(++guard, 200) << context << ": hand does not terminate";
                const bool canAct = engine.currentPlayer().has_value();
                GameEngine::Events events;
                if (canAct && chooser.nextBelow(100) < 30)
                {
                    auto result = engine.processAction({*engine.currentPlayer(), Fold{}});
                    ASSERT_TRUE(result) << context;
                    events = std::move(result).value();
                }
                else
                {
                    auto result = engine.advancePhase();
                    ASSERT_TRUE(result) << context << " phase=" << phaseName(engine.phase());
                    events = std::move(result).value();
                }
                checkEvents(events, variant, context);
                checkInvariants(engine, players, cardsPerPlayer, chips, context);
            }
        }
    }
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

        EXPECT_FALSE(engine.processAction({other, Fold{}}));                // out of turn
        EXPECT_FALSE(engine.processAction({PlayerId(99), Fold{}}));         // unknown
        EXPECT_FALSE(engine.processAction({actor, Check{}}));               // unsupported
        EXPECT_FALSE(engine.startHand());                                   // already running

        const auto after = engine.publicView();
        EXPECT_EQ(after.phase, before.phase) << context;
        EXPECT_EQ(after.handNumber, before.handNumber) << context;
        EXPECT_EQ(after.currentPlayer, before.currentPlayer) << context;
        for (std::size_t i = 0; i < after.players.size(); ++i)
        {
            EXPECT_EQ(after.players[i].handStatus, before.players[i].handStatus) << context;
            EXPECT_EQ(after.players[i].chips, before.players[i].chips) << context;
        }
    }
}
