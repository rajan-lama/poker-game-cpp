// Randomized Five-Card Draw sessions. Every seed is recorded in the failure message so a failing game
// can be replayed exactly (TESTING_STRATEGY.md §14).

#include "poker/common/SeededRandomProvider.hpp"
#include "poker/engine/GameEngine.hpp"
#include "poker/engine/PhaseTransitions.hpp"

#include "RandomMove.hpp"

#include <gtest/gtest.h>

#include <set>
#include <string>

using namespace poker::engine;
using poker::common::SeededRandomProvider;
using poker::domain::Card;
using poker::domain::ChipAmount;
using poker::domain::GameConfig;
using poker::domain::GameVariant;
using poker::domain::PlayerId;

namespace
{
    void checkInvariants(const GameEngine& engine, std::int64_t expectedChips, const std::string& context)
    {
        SCOPED_TRACE(context);
        const auto view = engine.publicView();

        std::int64_t chips = view.pot.value();
        for (const auto& player : view.players) { chips += player.chips.value(); ASSERT_GE(player.chips.value(), 0); }
        ASSERT_EQ(chips, expectedChips) << "chip conservation (stacks + pot)";
        ASSERT_TRUE(view.communityCards.empty()) << "Five-Card Draw has no community cards";

        std::set<std::string> seen;
        std::size_t total = 0;
        for (const auto& player : view.players)
        {
            const auto personal = engine.playerView(player.id).value().holeCards;
            ASSERT_TRUE(personal.size() == 5 || personal.empty()) << "every player always holds five cards";
            for (const Card& card : personal) { seen.insert(card.toString()); ++total; }
        }
        ASSERT_EQ(seen.size(), total) << "duplicate card";

        if (view.phase == GamePhase::Completed)
        {
            ASSERT_EQ(view.pot.value(), 0);
            ASSERT_FALSE(view.currentPlayer.has_value());
            return;
        }
        ASSERT_TRUE(view.currentPlayer.has_value()) << "a hand in progress is always waiting for someone";
        const auto personal = engine.playerView(*view.currentPlayer).value();
        if (view.phase == GamePhase::Draw)
        {
            ASSERT_TRUE(personal.maxDiscards.has_value());
            ASSERT_FALSE(personal.legalActions.has_value());
        }
        else
        {
            ASSERT_TRUE(view.phase == GamePhase::FirstBettingRound || view.phase == GamePhase::SecondBettingRound);
            ASSERT_TRUE(personal.legalActions.has_value());
            ASSERT_FALSE(personal.maxDiscards.has_value());
        }
    }
}

TEST(DrawSimulationTest, RandomSessionsKeepEveryInvariant)
{
    std::size_t draws = 0;
    std::size_t cardsExchanged = 0;
    std::size_t showdowns = 0;
    std::size_t reachedSecondRound = 0;

    for (std::uint64_t seed = 1; seed <= 300; ++seed)
    {
        SeededRandomProvider chooser(seed * 104729);
        const std::size_t players = 2 + chooser.nextBelow(8);   // 2..9
        GameConfig config = GameConfig::defaultsFor(GameVariant::FiveCardDraw);
        config.startingChips = ChipAmount(static_cast<std::int64_t>(100 + chooser.nextBelow(900)));
        config.maxDrawCards = chooser.nextBelow(6);              // 0..5
        const std::string context = "seed=" + std::to_string(seed) + " players=" + std::to_string(players) +
                                    " maxDraw=" + std::to_string(config.maxDrawCards);

        std::vector<PlayerRegistration> registrations;
        for (std::size_t i = 1; i <= players; ++i)
        {
            registrations.push_back({PlayerId(static_cast<std::uint32_t>(i)), "P" + std::to_string(i)});
        }
        auto created = GameEngine::create(config, registrations, std::make_unique<SeededRandomProvider>(seed));
        ASSERT_TRUE(created) << context;
        GameEngine engine = std::move(created).value();
        const std::int64_t chips = static_cast<std::int64_t>(players) * config.startingChips.value();

        for (int hand = 0; hand < 30 && !engine.isSessionOver(); ++hand)
        {
            auto started = engine.startHand();
            ASSERT_TRUE(started) << context;
            ASSERT_NO_FATAL_FAILURE(checkInvariants(engine, chips, context));

            int guard = 0;
            while (engine.phase() != GamePhase::Completed)
            {
                ASSERT_LT(++guard, 300) << context << ": hand does not terminate";
                const PlayerId actor = *engine.currentPlayer();
                const auto view = engine.playerView(actor).value();
                GameEngine::Events events;
                if (view.maxDiscards)
                {
                    // Discard a random number of random cards, never more than allowed.
                    const std::size_t count = chooser.nextBelow(*view.maxDiscards + 1);
                    std::vector<Card> hand5 = view.holeCards;
                    std::vector<Card> discards;
                    for (std::size_t i = 0; i < count; ++i)
                    {
                        const std::size_t pick = chooser.nextBelow(hand5.size());
                        discards.push_back(hand5[pick]);
                        hand5.erase(hand5.begin() + static_cast<std::ptrdiff_t>(pick));
                    }
                    auto result = engine.processDraw(actor, discards);
                    ASSERT_TRUE(result) << context << ": a legal draw was rejected, error " << static_cast<int>(result.error());
                    events = std::move(result).value();
                    ++draws;
                    cardsExchanged += count;
                }
                else
                {
                    auto result = engine.processAction({actor, poker::testing::chooseRandomMove(*view.legalActions, chooser)});
                    ASSERT_TRUE(result) << context << ": a legal move was rejected, error " << static_cast<int>(result.error());
                    events = std::move(result).value();
                }
                for (const GameEvent& event : events)
                {
                    if (const auto* change = std::get_if<PhaseChanged>(&event.data))
                    {
                        ASSERT_TRUE(PhaseTransitions::isValidTransition(GameVariant::FiveCardDraw, change->from, change->to)) << context;
                        if (change->to == GamePhase::SecondBettingRound) { ++reachedSecondRound; }
                    }
                    if (std::holds_alternative<ShowdownStarted>(event.data)) { ++showdowns; }
                    if (std::holds_alternative<DrawCardsReceived>(event.data)) { ASSERT_FALSE(event.isPublic()) << context; }
                }
                ASSERT_NO_FATAL_FAILURE(checkInvariants(engine, chips, context));
            }
        }
    }
    EXPECT_GT(draws, 1000U);
    EXPECT_GT(cardsExchanged, 1000U);
    EXPECT_GT(showdowns, 200U);
    EXPECT_GT(reachedSecondRound, 200U);
}
