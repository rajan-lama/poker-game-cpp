// Complete Pot-Limit Omaha hands with every card fixed. Defaults (GameConfig::defaultsFor): blinds 5/10,
// 1000 chips, Pot-Limit. Heads-up the dealer (seat 0, P1) is the small blind and acts first before the flop.

#include "poker/engine/GameEngine.hpp"

#include "StackedRandomProvider.hpp"

#include <gtest/gtest.h>

#include <variant>

using namespace poker::engine;
using poker::domain::BettingStructure;
using poker::domain::ChipAmount;
using poker::domain::GameConfig;
using poker::domain::GameVariant;
using poker::domain::PlayerId;
using poker::testing::StackedRandomProvider;
using poker::testing::cards;
using poker::testing::handDeck;

namespace
{
    using Events = GameEngine::Events;

    GameEngine makeGame(const std::vector<std::string_view>& holes, std::string_view board,
                        std::vector<std::int64_t> stacks = {}, GameVariant variant = GameVariant::Omaha)
    {
        std::vector<PlayerRegistration> players;
        for (std::size_t i = 0; i < holes.size(); ++i)
        {
            PlayerRegistration registration{PlayerId(static_cast<std::uint32_t>(i + 1)), "P" + std::to_string(i + 1)};
            if (i < stacks.size()) { registration.startingChips = ChipAmount(stacks[i]); }
            players.push_back(std::move(registration));
        }
        return GameEngine::create(GameConfig::defaultsFor(variant), players,
                                  std::make_unique<StackedRandomProvider>(
                                      std::vector<std::vector<poker::domain::Card>>{handDeck(holes, board)}))
            .value();
    }

    Events act(GameEngine& engine, std::uint32_t player, ActionKind kind)
    {
        auto result = engine.processAction({PlayerId(player), std::move(kind)});
        EXPECT_TRUE(result) << "P" << player << " rejected, error " << (result ? 0 : static_cast<int>(result.error()));
        return result ? std::move(result).value() : Events{};
    }

    void playPassively(GameEngine& engine)
    {
        for (int guard = 0; guard < 100 && engine.phase() != GamePhase::Completed; ++guard)
        {
            const auto current = engine.currentPlayer();
            ASSERT_TRUE(current.has_value());
            const auto legal = engine.playerView(*current).value().legalActions;
            act(engine, current->value(), legal->canCheck ? ActionKind{Check{}} : ActionKind{Call{}});
        }
    }

    std::int64_t chips(const GameEngine& engine, std::uint32_t player)
    {
        return engine.publicView().players[player - 1].chips.value();
    }

    std::vector<poker::domain::Card> holeCardsOf(const GameEngine& engine, std::uint32_t player)
    {
        return engine.playerView(PlayerId(player)).value().holeCards;
    }

    template <typename T>
    std::vector<T> eventsOf(const Events& events)
    {
        std::vector<T> out;
        for (const auto& event : events)
        {
            if (const T* payload = std::get_if<T>(&event.data)) { out.push_back(*payload); }
        }
        return out;
    }
}

TEST(OmahaScenarioTest, EveryPlayerIsDealtFourPrivateCardsAndOmahaDefaultsToPotLimit)
{
    GameEngine engine = makeGame({"Ah Ad 2c 3d", "Kh Kd 5c 6d", "Qs Qc 3c 8h"}, "2s 7d 9h Jc 4s");
    ASSERT_TRUE(engine.startHand());

    EXPECT_EQ(engine.config().bettingStructure, BettingStructure::PotLimit);
    EXPECT_EQ(holeCardsOf(engine, 1), cards("Ah Ad 2c 3d"));
    EXPECT_EQ(holeCardsOf(engine, 2), cards("Kh Kd 5c 6d"));
    EXPECT_EQ(holeCardsOf(engine, 3), cards("Qs Qc 3c 8h"));
    for (const auto& player : engine.publicView().players) { EXPECT_EQ(player.cardCount, 4U); }
}

// Board 5s 6d 7h 8c 2c. P1 holds 9c, so 9-8-7-6-5 would be a straight, but Omaha needs exactly TWO hole cards
// and P1's other cards (Kd Kc Jh) do not help: P1 has only a pair of kings. P2's 4h 3d make 3-4-5-6-7.
// Heads-up, the small blind calls and the big blind checks down: the pot is 20.
// Omaha: P2 wins, 990 / 1010. The same cards in Hold'em (P1 "9c Kd", P2 "4h 3d") give P1 the nine-high straight.
TEST(OmahaScenarioTest, AStraightNeedingOnlyOneHoleCardDoesNotCount)
{
    GameEngine omaha = makeGame({"9c Kd Kc Jh", "4h 3d Qc Qd"}, "5s 6d 7h 8c 2c");
    ASSERT_TRUE(omaha.startHand());
    playPassively(omaha);
    EXPECT_EQ(chips(omaha, 1), 990);
    EXPECT_EQ(chips(omaha, 2), 1010);

    GameEngine holdem = makeGame({"9c Kd", "4h 3d"}, "5s 6d 7h 8c 2c", {}, GameVariant::TexasHoldem);
    ASSERT_TRUE(holdem.startHand());
    playPassively(holdem);
    EXPECT_EQ(chips(holdem, 1), 1010);
    EXPECT_EQ(chips(holdem, 2), 990);
}

// The board holds four kings (Ks Kd Kh Kc) and a 2. In Hold'em the board's quads would simply play, but in Omaha a hand
// is exactly two hole cards plus exactly three board cards, so the best any player can make from these kings is trips.
// P1 "As Ad 3c 4d": K K K (three board kings) + A A = full house, kings full of aces.
// P2 "Qs Qd 5c 6d": K K K + Q Q = kings full of queens. P1 wins: 1010 / 990.
TEST(OmahaScenarioTest, ABoardOfQuadsPlaysAsTripsWithExactlyTwoHoleCards)
{
    GameEngine engine = makeGame({"As Ad 3c 4d", "Qs Qd 5c 6d"}, "Ks Kd Kh Kc 2s");
    ASSERT_TRUE(engine.startHand());
    playPassively(engine);

    EXPECT_EQ(chips(engine, 1), 1010);
    EXPECT_EQ(chips(engine, 2), 990);
}

// Both players' best five cards are A A + K Q 9 (two hole aces, three board cards), so the pot of 20 is split 10 / 10.
TEST(OmahaScenarioTest, IdenticalBestHandsSplitThePot)
{
    GameEngine engine = makeGame({"As Ad 2c 3d", "Ah Ac 2d 3c"}, "Ks Qd 7h 5c 9s");
    ASSERT_TRUE(engine.startHand());
    playPassively(engine);

    EXPECT_EQ(chips(engine, 1), 1000);
    EXPECT_EQ(chips(engine, 2), 1000);
}

// Stacks 20 / 30 / 50, all in before the flop. Each shove is within the pot-limit cap (a larger one would be refused,
// see PotLimitRefusesAnAllInLargerThanThePot). P1 has three sevens (7c 7h + board 7d), P2 a pair of kings, P3 a
// pair of queens; the board 2s 7d 9h Jc 4s gives nobody a straight or flush with exactly two hole cards.
// Contributions 20 / 30 / 50: main pot 3 x 20 = 60 to P1, side pot 2 x 10 = 20 to P2, P3's unmatched 20 is returned.
TEST(OmahaScenarioTest, ThreeAllInsMakeAMainPotASidePotAndAReturn)
{
    GameEngine engine = makeGame({"Ac Ad 7c 7h", "Kh Kd 5c 6d", "Qs Qc 3d 6h"}, "2s 7d 9h Jc 4s", {20, 30, 50});
    ASSERT_TRUE(engine.startHand());
    Events events = act(engine, 1, AllIn{});
    for (const auto& e : act(engine, 2, AllIn{})) { events.push_back(e); }
    for (const auto& e : act(engine, 3, AllIn{})) { events.push_back(e); }

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(chips(engine, 1), 60);
    EXPECT_EQ(chips(engine, 2), 20);
    EXPECT_EQ(chips(engine, 3), 20);
    ASSERT_EQ(eventsOf<UncalledBetReturned>(events).size(), 1U);
    EXPECT_EQ(eventsOf<UncalledBetReturned>(events)[0].amount, ChipAmount(20));
    EXPECT_EQ(eventsOf<PotAwarded>(events).size(), 2U);
}

// Before the flop the first player faces a pot of 15 (blinds 5 + 10) with the cap at 10 + 15 + 10 = 35 in a
// three-way game. A 100-chip all-in is more than the pot allows, so it is refused and nothing changes.
TEST(OmahaScenarioTest, PotLimitRefusesAnAllInLargerThanThePot)
{
    GameEngine engine = makeGame({"Ac Ad 7c 7h", "Kh Kd 5c 6d", "Qs Qc 3d 6h"}, "2s 7d 9h Jc 4s", {100, 300, 500});
    ASSERT_TRUE(engine.startHand());
    const auto before = engine.publicView();

    EXPECT_EQ(engine.processAction({PlayerId(1), AllIn{}}).error(), ActionError::AboveMaximum);

    EXPECT_EQ(engine.publicView().pot, before.pot);
    EXPECT_EQ(chips(engine, 1), 100);
    EXPECT_EQ(engine.currentPlayer(), PlayerId(1));
}

// Pot-Limit (DECISIONS.md D-13): the largest raise TO is current bet + pot + amount to call.
// Heads-up before the flop the small blind (5 posted) faces a big blind of 10 with a pot of 15:
// 10 + 15 + 5 = 30. A raise to 31 is refused and a raise to 30 is accepted; the other player then faces 20 more.
TEST(OmahaScenarioTest, PotLimitCapsARaiseAtThePotSize)
{
    GameEngine engine = makeGame({"Ah Ad 2c 3d", "Kh Kd 5c 6d"}, "2s 7d 9h Jc 4s");
    ASSERT_TRUE(engine.startHand());

    const auto legal = engine.playerView(PlayerId(1)).value().legalActions;
    ASSERT_TRUE(legal.has_value());
    EXPECT_EQ(legal->maxRaiseTo, ChipAmount(30));

    EXPECT_EQ(engine.processAction({PlayerId(1), Raise{ChipAmount(31)}}).error(), ActionError::AboveMaximum);
    ASSERT_TRUE(engine.processAction({PlayerId(1), Raise{ChipAmount(30)}}));
    EXPECT_EQ(engine.playerView(PlayerId(2)).value().legalActions->callAmount, ChipAmount(20));
}
