#include "poker/application/BotPlayer.hpp"

#include "poker/common/SeededRandomProvider.hpp"
#include "poker/engine/GameEngine.hpp"

#include <gtest/gtest.h>

using namespace poker;
using namespace poker::engine;
using application::BotDraw;
using application::chooseBotMove;
using domain::GameVariant;

// Bots play whole sessions against each other: every move they pick must be accepted by the engine,
// chips must be conserved, and hands must end.
TEST(BotPlayerTest, EveryMoveIsLegalInEveryVariantAndStructure)
{
    std::size_t raises = 0;
    std::size_t exchanges = 0;
    for (const auto variant : {GameVariant::TexasHoldem, GameVariant::Omaha, GameVariant::FiveCardDraw})
    {
        for (std::uint64_t seed = 1; seed <= 60; ++seed)
        {
            auto config = domain::GameConfig::defaultsFor(variant);
            config.startingChips = domain::ChipAmount(200);
            if (variant != GameVariant::FiveCardDraw)
            {
                config.bettingStructure = static_cast<domain::BettingStructure>(seed % 3);
            }
            std::vector<PlayerRegistration> players;
            const auto count = static_cast<std::uint32_t>(2 + seed % 8);
            for (std::uint32_t i = 1; i <= count; ++i) { players.push_back({domain::PlayerId(i), "Bot " + std::to_string(i)}); }
            auto engine = GameEngine::create(config, players, std::make_unique<common::SeededRandomProvider>(seed)).value();

            for (int hand = 0; hand < 20 && !engine.isSessionOver(); ++hand)
            {
                ASSERT_TRUE(engine.startHand());
                for (int moves = 0; engine.phase() != GamePhase::Completed; ++moves)
                {
                    ASSERT_LT(moves, 500) << "seed " << seed;
                    const auto actor = engine.currentPlayer().value();
                    const auto move = chooseBotMove(engine.playerView(actor).value(), variant);
                    if (const auto* draw = std::get_if<BotDraw>(&move))
                    {
                        exchanges += draw->discards.empty() ? 0U : 1U;
                        ASSERT_TRUE(engine.processDraw(actor, draw->discards)) << "seed " << seed;
                    }
                    else
                    {
                        const auto& action = std::get<ActionKind>(move);
                        raises += std::holds_alternative<Raise>(action) ? 1U : 0U;
                        ASSERT_TRUE(engine.processAction({actor, action})) << "seed " << seed;
                    }
                }
                std::int64_t chips = 0;
                for (const auto& player : engine.publicView().players) { chips += player.chips.value(); }
                ASSERT_EQ(chips, 200 * static_cast<std::int64_t>(count)) << "seed " << seed;
            }
        }
    }
    EXPECT_GT(raises, 0U);
    EXPECT_GT(exchanges, 0U);
}
