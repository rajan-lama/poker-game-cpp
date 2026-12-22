// Five-Card Draw hands with every card fixed. Defaults used throughout (GameConfig::defaultsFor):
// ante 5, no blinds, Fixed-Limit with bets of 10 before the draw and 20 after, up to 3 cards replaced.
// The dealer starts at seat 0, so the player in seat 1 acts and draws first.

#include "poker/common/SeededRandomProvider.hpp"
#include "poker/engine/GameEngine.hpp"

#include "StackedRandomProvider.hpp"

#include <gtest/gtest.h>

#include <set>
#include <variant>

using namespace poker::engine;
using poker::common::SeededRandomProvider;
using poker::domain::Card;
using poker::domain::ChipAmount;
using poker::domain::GameConfig;
using poker::domain::GameVariant;
using poker::domain::PlayerId;
using poker::testing::StackedRandomProvider;
using poker::testing::cards;
using poker::testing::drawDeck;

namespace
{
    using Events = GameEngine::Events;
    using Deck = std::vector<Card>;

    GameConfig drawConfig(std::size_t maxDrawCards = 3)
    {
        GameConfig config = GameConfig::defaultsFor(GameVariant::FiveCardDraw);
        config.maxDrawCards = maxDrawCards;
        return config;
    }

    GameEngine makeGame(const std::vector<std::string_view>& holes, std::string_view replacements,
                        std::vector<std::int64_t> stacks = {}, GameConfig config = drawConfig())
    {
        std::vector<PlayerRegistration> players;
        for (std::size_t i = 0; i < holes.size(); ++i)
        {
            PlayerRegistration registration{PlayerId(static_cast<std::uint32_t>(i + 1)), "P" + std::to_string(i + 1)};
            if (i < stacks.size()) { registration.startingChips = ChipAmount(stacks[i]); }
            players.push_back(std::move(registration));
        }
        return GameEngine::create(
                   config, players,
                   std::make_unique<StackedRandomProvider>(std::vector<Deck>{drawDeck(holes, replacements)}))
            .value();
    }

    Events act(GameEngine& engine, std::uint32_t player, ActionKind kind)
    {
        auto result = engine.processAction({PlayerId(player), std::move(kind)});
        EXPECT_TRUE(result) << "P" << player << " action rejected, error " << (result ? 0 : static_cast<int>(result.error()));
        return result ? std::move(result).value() : Events{};
    }

    Events draw(GameEngine& engine, std::uint32_t player, std::string_view discards = "")
    {
        auto result = engine.processDraw(PlayerId(player), cards(discards));
        EXPECT_TRUE(result) << "P" << player << " draw rejected, error " << (result ? 0 : static_cast<int>(result.error()));
        return result ? std::move(result).value() : Events{};
    }

    std::int64_t chips(const GameEngine& engine, std::uint32_t player)
    {
        return engine.publicView().players[player - 1].chips.value();
    }

    std::vector<Card> holeCardsOf(const GameEngine& engine, std::uint32_t player)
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

    /// Everyone checks until the draw begins.
    void checkAroundToTheDraw(GameEngine& engine)
    {
        for (int guard = 0; guard < 20 && engine.phase() == GamePhase::FirstBettingRound; ++guard)
        {
            act(engine, engine.currentPlayer()->value(), Check{});
        }
        ASSERT_EQ(engine.phase(), GamePhase::Draw);
    }
}

// Heads-up. Antes 5 + 5 = 10. Both check. P2 (left of the dealer) stands pat with a pair of kings; P1 throws away
// 2c 7d 9s and receives Ac 6c 6d, making A A A 6 6, a full house. P2 bets the big bet of 20, P1 calls.
// Pot = 10 + 20 + 20 = 50. P1: 1000 - 5 - 20 + 50 = 1025. P2: 1000 - 5 - 20 = 975.
TEST(DrawScenarioTest, AFullHandWithADrawAndTwoBettingRounds)
{
    GameEngine engine = makeGame({"Ah Ad 2c 7d 9s", "Kh Kc 3d 4s 8h"}, "Ac 6c 6d");
    const auto started = engine.startHand();
    ASSERT_TRUE(started);
    EXPECT_EQ(engine.phase(), GamePhase::FirstBettingRound);
    EXPECT_EQ(engine.publicView().pot, ChipAmount(10));
    EXPECT_EQ(engine.currentPlayer(), PlayerId(2));
    EXPECT_EQ(holeCardsOf(engine, 1), cards("Ah Ad 2c 7d 9s"));
    EXPECT_EQ(holeCardsOf(engine, 2), cards("Kh Kc 3d 4s 8h"));

    act(engine, 2, Check{});
    act(engine, 1, Check{});
    ASSERT_EQ(engine.phase(), GamePhase::Draw);
    EXPECT_EQ(engine.currentPlayer(), PlayerId(2));

    const auto standPat = draw(engine, 2);
    EXPECT_EQ(eventsOf<PlayerDrew>(standPat).at(0).count, 0U);
    EXPECT_EQ(engine.currentPlayer(), PlayerId(1));
    const auto exchange = draw(engine, 1, "2c 7d 9s");

    EXPECT_EQ(eventsOf<PlayerDrew>(exchange).at(0).count, 3U);
    EXPECT_EQ(holeCardsOf(engine, 1), cards("Ah Ad Ac 6c 6d"));
    EXPECT_EQ(engine.phase(), GamePhase::SecondBettingRound);
    EXPECT_EQ(engine.currentPlayer(), PlayerId(2));

    act(engine, 2, Bet{ChipAmount(20)});
    const auto events = act(engine, 1, Call{});

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(chips(engine, 1), 1025);
    EXPECT_EQ(chips(engine, 2), 975);
    const auto showdown = eventsOf<ShowdownStarted>(events).at(0);
    for (const auto& hand : showdown.hands)
    {
        EXPECT_EQ(hand.handName, hand.player == PlayerId(1) ? "Full House" : "One Pair");
    }
}

// Both players stand pat and check twice. The pot is just the two antes (10). P1's flush beats P2's straight,
// so P1 ends on 1000 - 5 + 10 = 1005 and P2 on 995.
TEST(DrawScenarioTest, EveryoneStandingPatGoesStraightToTheSecondRound)
{
    GameEngine engine = makeGame({"Ah 9h 6h 4h 2h", "9c 8d 7s 6d 5c"}, "");
    ASSERT_TRUE(engine.startHand());
    checkAroundToTheDraw(engine);
    draw(engine, 2);
    draw(engine, 1);
    ASSERT_EQ(engine.phase(), GamePhase::SecondBettingRound);
    act(engine, 2, Check{});
    act(engine, 1, Check{});

    EXPECT_EQ(chips(engine, 1), 1005);
    EXPECT_EQ(chips(engine, 2), 995);
}

TEST(DrawScenarioTest, PlayersDrawInTurnStartingLeftOfTheDealerAndNeverOutOfTurn)
{
    GameEngine engine = makeGame({"2c 3d 4h 5s 7c", "2d 3h 4s 6c 8d", "2h 3s 4c 6d 9c"}, "As Ks Qs");
    ASSERT_TRUE(engine.startHand());
    checkAroundToTheDraw(engine);
    ASSERT_EQ(engine.currentPlayer(), PlayerId(2));

    const auto early = engine.processDraw(PlayerId(1), {});
    EXPECT_EQ(early.error(), DrawError::NotPlayersTurn);
    EXPECT_EQ(engine.currentPlayer(), PlayerId(2));

    draw(engine, 2, "6c");
    EXPECT_EQ(engine.currentPlayer(), PlayerId(3));
    draw(engine, 3, "6d");
    EXPECT_EQ(engine.currentPlayer(), PlayerId(1));
    draw(engine, 1, "7c");
    EXPECT_EQ(engine.phase(), GamePhase::SecondBettingRound);
    // Replacements come off the stock in turn order.
    EXPECT_EQ(holeCardsOf(engine, 2), cards("2d 3h 4s 8d As"));
    EXPECT_EQ(holeCardsOf(engine, 3), cards("2h 3s 4c 9c Ks"));
    EXPECT_EQ(holeCardsOf(engine, 1), cards("2c 3d 4h 5s Qs"));
}

TEST(DrawScenarioTest, RejectedExchangesChangeNothing)
{
    GameEngine engine = makeGame({"Ah Ad 2c 7d 9s", "Kh Kc 3d 4s 8h"}, "Ac 6c 6d 5h");
    ASSERT_TRUE(engine.startHand());
    EXPECT_EQ(engine.processDraw(PlayerId(2), {}).error(), DrawError::NoDrawInProgress);   // still betting
    checkAroundToTheDraw(engine);
    const auto before2 = holeCardsOf(engine, 2);
    const auto before1 = holeCardsOf(engine, 1);

    EXPECT_EQ(engine.processDraw(PlayerId(99), {}).error(), DrawError::UnknownPlayer);
    EXPECT_EQ(engine.processDraw(PlayerId(1), cards("2c")).error(), DrawError::NotPlayersTurn);
    EXPECT_EQ(engine.processDraw(PlayerId(2), cards("Kh Kc 3d 4s")).error(), DrawError::TooManyDiscards);
    EXPECT_EQ(engine.processDraw(PlayerId(2), cards("Ah")).error(), DrawError::CardNotInHand);   // another player's card
    EXPECT_EQ(engine.processDraw(PlayerId(2), cards("Kh 2d")).error(), DrawError::CardNotInHand);
    EXPECT_EQ(engine.processDraw(PlayerId(2), cards("3d 3d")).error(), DrawError::DuplicateDiscard);

    EXPECT_EQ(holeCardsOf(engine, 2), before2);
    EXPECT_EQ(holeCardsOf(engine, 1), before1);
    EXPECT_EQ(engine.currentPlayer(), PlayerId(2));
    EXPECT_EQ(engine.phase(), GamePhase::Draw);
    // After all that, the very same cards are still on top of the stock.
    draw(engine, 2, "3d");
    EXPECT_EQ(holeCardsOf(engine, 2), cards("Kh Kc 4s 8h Ac"));
}

TEST(DrawScenarioTest, TheReplacementLimitIsConfigurable)
{
    GameEngine five = makeGame({"2c 3d 4h 5s 7c", "2d 3h 4s 6c 8d"}, "As Ks Qs Js Ts", {}, drawConfig(5));
    ASSERT_TRUE(five.startHand());
    checkAroundToTheDraw(five);
    EXPECT_EQ(five.playerView(PlayerId(2)).value().maxDiscards, std::size_t{5});
    draw(five, 2, "2d 3h 4s 6c 8d");
    EXPECT_EQ(holeCardsOf(five, 2), cards("As Ks Qs Js Ts"));

    GameEngine none = makeGame({"2c 3d 4h 5s 7c", "2d 3h 4s 6c 8d"}, "As", {}, drawConfig(0));
    ASSERT_TRUE(none.startHand());
    checkAroundToTheDraw(none);
    EXPECT_EQ(none.processDraw(PlayerId(2), cards("2d")).error(), DrawError::TooManyDiscards);
    draw(none, 2);   // standing pat is always allowed
    EXPECT_EQ(none.currentPlayer(), PlayerId(1));
}

TEST(DrawScenarioTest, TheDrawerSeesTheirOptionsAndOnlyTheyReceiveTheirNewCards)
{
    GameEngine engine = makeGame({"Ah Ad 2c 7d 9s", "Kh Kc 3d 4s 8h"}, "Ac 6c");
    ASSERT_TRUE(engine.startHand());
    checkAroundToTheDraw(engine);

    const auto drawer = engine.playerView(PlayerId(2)).value();
    const auto waiting = engine.playerView(PlayerId(1)).value();
    EXPECT_EQ(drawer.maxDiscards, std::size_t{3});
    EXPECT_FALSE(drawer.legalActions.has_value());   // no betting during the draw
    EXPECT_FALSE(waiting.maxDiscards.has_value());

    const auto events = draw(engine, 2, "3d 4s");

    for (const GameEvent& event : events)
    {
        if (std::holds_alternative<DrawCardsReceived>(event.data))
        {
            EXPECT_FALSE(event.isPublic());
            EXPECT_TRUE(event.isVisibleTo(PlayerId(2)));
            EXPECT_FALSE(event.isVisibleTo(PlayerId(1)));
        }
        if (const auto* drew = std::get_if<PlayerDrew>(&event.data)) { EXPECT_TRUE(event.isPublic()); EXPECT_EQ(drew->count, 2U); }
    }
    EXPECT_EQ(eventsOf<DrawCardsReceived>(events).at(0).cards, cards("Ac 6c"));
    for (const auto& player : engine.publicView().players) { EXPECT_FALSE(player.revealedCards.has_value()); }
}

TEST(DrawScenarioTest, IfEveryoneButOneFoldsBeforeTheDrawTheHandEndsAtOnce)
{
    GameEngine engine = makeGame({"2c 3d 4h 5s 7c", "2d 3h 4s 6c 8d", "2h 3s 4c 6d 9c"}, "");
    ASSERT_TRUE(engine.startHand());
    act(engine, 2, Bet{ChipAmount(10)});
    act(engine, 3, Fold{});
    const auto events = act(engine, 1, Fold{});

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    // P2 wins the antes of 15; the unmatched bet of 10 comes back: 1000 - 5 + 15 = 1010.
    EXPECT_EQ(chips(engine, 2), 1010);
    EXPECT_EQ(chips(engine, 1), 995);
    EXPECT_EQ(chips(engine, 3), 995);
    EXPECT_TRUE(eventsOf<PlayerDrew>(events).empty());
    EXPECT_EQ(engine.processDraw(PlayerId(2), {}).error(), DrawError::NoDrawInProgress);
}

TEST(DrawScenarioTest, AFoldedPlayerDoesNotDraw)
{
    GameEngine engine = makeGame({"2c 3d 4h 5s 7c", "2d 3h 4s 6c 8d", "2h 3s 4c 6d 9c"}, "As");
    ASSERT_TRUE(engine.startHand());
    act(engine, 2, Check{});
    act(engine, 3, Fold{});
    act(engine, 1, Check{});

    ASSERT_EQ(engine.phase(), GamePhase::Draw);
    EXPECT_EQ(engine.currentPlayer(), PlayerId(2));
    draw(engine, 2, "8d");
    EXPECT_EQ(engine.currentPlayer(), PlayerId(1));   // P3 is skipped
    EXPECT_EQ(engine.processDraw(PlayerId(3), {}).error(), DrawError::NotPlayersTurn);
}

// P2 has only 15 chips: after the ante of 5 it bets its last 10 and is all-in; P1 calls 10. An all-in player still
// draws, but with only P1 able to bet there is no second round. P2 draws Kc Ks 2h and makes four kings.
// Pot = 15 + 15 = 30 goes to P2. P1: 1000 - 15 = 985, P2: 30.
TEST(DrawScenarioTest, AnAllInPlayerStillDrawsAndTheSecondRoundIsSkipped)
{
    GameEngine engine = makeGame({"Ah As 2c 3d 4h", "Kh Kd 5c 6d 9h"}, "Kc Ks 2h", {1000, 15});
    ASSERT_TRUE(engine.startHand());
    act(engine, 2, Bet{ChipAmount(10)});
    act(engine, 1, Call{});
    ASSERT_EQ(engine.phase(), GamePhase::Draw);

    draw(engine, 2, "5c 6d 9h");
    const auto events = draw(engine, 1);

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(chips(engine, 1), 985);
    EXPECT_EQ(chips(engine, 2), 30);
    EXPECT_EQ(eventsOf<ShowdownStarted>(events).at(0).hands.size(), 2U);
}

// Nine players hold 45 cards, leaving a stock of 7. Everyone replaces three cards: after two draws only one card
// is left, so the third draw has to shuffle the muck back in (DECISIONS.md D-08). Whatever the shuffle does, no card
// may appear twice, and every player still has five.
TEST(DrawScenarioTest, TheMuckIsReshuffledWhenTheStockRunsOut)
{
    for (std::uint64_t seed = 1; seed <= 25; ++seed)
    {
        std::vector<PlayerRegistration> players;
        for (std::uint32_t i = 1; i <= 9; ++i) { players.push_back({PlayerId(i), "P" + std::to_string(i)}); }
        auto engine = GameEngine::create(drawConfig(), players, std::make_unique<SeededRandomProvider>(seed)).value();
        ASSERT_TRUE(engine.startHand());
        checkAroundToTheDraw(engine);

        for (std::uint32_t turn = 0; turn < 9; ++turn)
        {
            const PlayerId drawer = *engine.currentPlayer();
            const auto hand = holeCardsOf(engine, drawer.value());
            const std::vector<Card> discards(hand.begin(), hand.begin() + 3);
            ASSERT_TRUE(engine.processDraw(drawer, discards)) << "seed " << seed << " turn " << turn;
        }

        std::set<std::string> seen;
        for (std::uint32_t i = 1; i <= 9; ++i)
        {
            const auto hand = holeCardsOf(engine, i);
            EXPECT_EQ(hand.size(), 5U) << "seed " << seed;
            for (const Card& card : hand) { seen.insert(card.toString()); }
        }
        EXPECT_EQ(seen.size(), 45U) << "seed " << seed << ": a card was dealt twice";
        EXPECT_EQ(engine.phase(), GamePhase::SecondBettingRound);
    }
}

TEST(DrawScenarioTest, AFixedLimitRaiseInTheSecondRoundMustBeTheBigBet)
{
    GameEngine engine = makeGame({"2c 3d 4h 5s 7c", "2d 3h 4s 6c 8d"}, "");
    ASSERT_TRUE(engine.startHand());
    checkAroundToTheDraw(engine);
    draw(engine, 2);
    draw(engine, 1);

    const auto legal = engine.playerView(PlayerId(2)).value().legalActions;
    ASSERT_TRUE(legal.has_value());
    EXPECT_EQ(legal->maxBet, ChipAmount(20));
    EXPECT_FALSE(engine.processAction({PlayerId(2), Bet{ChipAmount(10)}}));   // the small bet is too small now
    EXPECT_TRUE(engine.processAction({PlayerId(2), Bet{ChipAmount(20)}}));
}

TEST(DrawScenarioTest, ABettingRoundBeforeTheDrawUsesTheSmallBet)
{
    GameEngine engine = makeGame({"2c 3d 4h 5s 7c", "2d 3h 4s 6c 8d"}, "");
    ASSERT_TRUE(engine.startHand());

    EXPECT_FALSE(engine.processAction({PlayerId(2), Bet{ChipAmount(20)}}));
    EXPECT_TRUE(engine.processAction({PlayerId(2), Bet{ChipAmount(10)}}));
}

TEST(DrawScenarioTest, DrawHasNoBlindsOnTheTable)
{
    GameEngine engine = makeGame({"2c 3d 4h 5s 7c", "2d 3h 4s 6c 8d", "2h 3s 4c 6d 9c"}, "");
    const auto events = engine.startHand().value();

    for (const auto& forced : eventsOf<ForcedBetPosted>(events)) { EXPECT_EQ(forced.kind, ForcedBetKind::Ante); }
    EXPECT_EQ(eventsOf<ForcedBetPosted>(events).size(), 3U);
    for (const auto& player : engine.publicView().players)
    {
        EXPECT_FALSE(player.isSmallBlind);
        EXPECT_FALSE(player.isBigBlind);
        EXPECT_EQ(player.cardCount, 5U);
    }
    EXPECT_TRUE(engine.publicView().communityCards.empty());
}
