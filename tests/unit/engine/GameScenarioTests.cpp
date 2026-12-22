// Complete hands played with every card fixed (StackedRandomProvider). Each expected payout
// is worked out by hand in the comment above its test, not read back from the engine.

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
using poker::domain::SeatStatus;
using poker::testing::StackedRandomProvider;
using poker::testing::cards;
using poker::testing::handDeck;

namespace
{
    using Events = GameEngine::Events;

    GameEngine makeGame(const std::vector<std::string_view>& holes, std::string_view board,
                        std::vector<std::int64_t> stacks = {}, GameVariant variant = GameVariant::TexasHoldem)
    {
        std::vector<PlayerRegistration> players;
        for (std::size_t i = 0; i < holes.size(); ++i)
        {
            PlayerRegistration registration{PlayerId(static_cast<std::uint32_t>(i + 1)), "P" + std::to_string(i + 1)};
            if (i < stacks.size()) { registration.startingChips = ChipAmount(stacks[i]); }
            players.push_back(std::move(registration));
        }
        const GameConfig config = GameConfig::defaultsFor(variant);
        return GameEngine::create(config, players,
                                  std::make_unique<StackedRandomProvider>(std::vector<std::vector<poker::domain::Card>>{handDeck(holes, board)}))
            .value();
    }

    Events act(GameEngine& engine, std::uint32_t player, ActionKind kind)
    {
        auto result = engine.processAction({PlayerId(player), std::move(kind)});
        EXPECT_TRUE(result) << "P" << player << " action rejected, error " << (result ? 0 : static_cast<int>(result.error()));
        return result ? std::move(result).value() : Events{};
    }

    void append(Events& all, Events more)
    {
        all.insert(all.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
    }

    /// Everyone still to act checks, or calls when a bet is owed, until the hand is over.
    Events playPassively(GameEngine& engine)
    {
        Events all;
        for (int guard = 0; guard < 100 && engine.phase() != GamePhase::Completed; ++guard)
        {
            const auto current = engine.currentPlayer();
            if (!current) { ADD_FAILURE() << "nobody to act"; break; }
            const auto legal = engine.playerView(*current).value().legalActions;
            append(all, act(engine, current->value(), legal->canCheck ? ActionKind{Check{}} : ActionKind{Call{}}));
        }
        return all;
    }

    std::int64_t chips(const GameEngine& engine, std::uint32_t player)
    {
        return engine.publicView().players[player - 1].chips.value();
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

TEST(StackedDeckTest, TheEngineDealsExactlyTheStackedCards)
{
    GameEngine engine = makeGame({"Ah Kh", "9c 9d", "2c 3d"}, "Qh 7h 2h 3s 4d");
    ASSERT_TRUE(engine.startHand());

    EXPECT_EQ(engine.playerView(PlayerId(1)).value().holeCards, cards("Ah Kh"));
    EXPECT_EQ(engine.playerView(PlayerId(2)).value().holeCards, cards("9c 9d"));
    EXPECT_EQ(engine.playerView(PlayerId(3)).value().holeCards, cards("2c 3d"));
    playPassively(engine);
    EXPECT_EQ(engine.publicView().communityCards, cards("Qh 7h 2h 3s 4d"));
}

// Heads-up, checked down. Ah Kh makes a heart flush (A K Q 7 2... board Qh 7h 2h); 9c 9d is a pair.
// The big blind and small blind each put in 10, so the winner collects 20: 1010 and 990.
TEST(GameScenarioTest, HeadsUpFlushBeatsAPair)
{
    GameEngine engine = makeGame({"Ah Kh", "9c 9d"}, "2h 7h Qh 3s 4d");
    ASSERT_TRUE(engine.startHand());

    const auto events = playPassively(engine);

    EXPECT_EQ(chips(engine, 1), 1010);
    EXPECT_EQ(chips(engine, 2), 990);
    const auto showdown = eventsOf<ShowdownStarted>(events).front();
    for (const auto& hand : showdown.hands)
    {
        EXPECT_EQ(hand.handName, hand.player == PlayerId(1) ? "Flush" : "One Pair");
    }
}

// Three players. P1 (dealer) calls 10, the small blind P2 folds after posting 5, P3 (big blind) checks.
// The board is a royal flush in spades, so P1 and P3 tie. Pot = 10 + 5 + 10 = 25, split 12 / 13.
// The odd chip goes to the first winner clockwise from the dealer: P3 (P2 has folded).
// P1 1000 - 10 + 12 = 1002, P2 995, P3 1000 - 10 + 13 = 1003.
TEST(GameScenarioTest, ASplitPotGivesTheOddChipToTheFirstWinnerLeftOfTheDealer)
{
    GameEngine engine = makeGame({"2c 3d", "4c 5d", "6c 7d"}, "Ts Js Qs Ks As");
    ASSERT_TRUE(engine.startHand());
    act(engine, 1, Call{});
    act(engine, 2, Fold{});
    act(engine, 3, Check{});

    const auto events = playPassively(engine);

    EXPECT_EQ(chips(engine, 1), 1002);
    EXPECT_EQ(chips(engine, 2), 995);
    EXPECT_EQ(chips(engine, 3), 1003);
    EXPECT_EQ(eventsOf<PotAwarded>(events).size(), 2U);
}

// Buy-ins 100 / 300 / 500, everyone all-in before the flop.
// Contributions 100, 300, 500. P3's extra 200 is unmatched and comes back.
// Main pot 3 x 100 = 300 (all three eligible); side pot 2 x 200 = 400 (P2 and P3 only).
// P1 has aces and wins the main pot: 300. P2 has kings and beats P3's queens for the side pot: 400. P3: 200 back.
TEST(GameScenarioTest, ThreeAllInsWithDifferentStacksMakeAMainPotASidePotAndAReturn)
{
    GameEngine engine = makeGame({"As Ad", "Kh Kd", "Qs Qc"}, "2c 7d 9h Jc 4s", {100, 300, 500});
    ASSERT_TRUE(engine.startHand());
    Events events = act(engine, 1, AllIn{});
    append(events, act(engine, 2, AllIn{}));
    append(events, act(engine, 3, AllIn{}));

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(chips(engine, 1), 300);
    EXPECT_EQ(chips(engine, 2), 400);
    EXPECT_EQ(chips(engine, 3), 200);
    const auto returned = eventsOf<UncalledBetReturned>(events);
    ASSERT_EQ(returned.size(), 1U);
    EXPECT_EQ(returned[0].player, PlayerId(3));
    EXPECT_EQ(returned[0].amount, ChipAmount(200));
    const auto awards = eventsOf<PotAwarded>(events);
    ASSERT_EQ(awards.size(), 2U);
    EXPECT_EQ(awards[0].potIndex, 0U);
    EXPECT_EQ(awards[0].amount, ChipAmount(300));
    EXPECT_EQ(awards[1].potIndex, 1U);
    EXPECT_EQ(awards[1].player, PlayerId(2));
    EXPECT_EQ(awards[1].amount, ChipAmount(400));
}

// P3 holds only 7 chips, so the big blind is posted short and P3 is all-in. P1 and P2 each put in 10.
// Contributions 10, 10, 7: main pot 3 x 7 = 21 (everyone), side pot 2 x 3 = 6 (P1 and P2).
// P3 (kings) wins the main pot, P1 (queens) beats P2 (seven high) for the side pot.
// P1 1000 - 10 + 6 = 996, P2 990, P3 7 - 7 + 21 = 21. Total 2007 = 1000 + 1000 + 7.
TEST(GameScenarioTest, AShortBigBlindIsAllInAndCreatesASidePot)
{
    GameEngine engine = makeGame({"Qs Qd", "7h 2d", "Ks Kd"}, "3c 5d 9h Js 4h", {1000, 1000, 7});
    ASSERT_TRUE(engine.startHand());
    EXPECT_EQ(chips(engine, 3), 0);

    playPassively(engine);

    EXPECT_EQ(chips(engine, 1), 996);
    EXPECT_EQ(chips(engine, 2), 990);
    EXPECT_EQ(chips(engine, 3), 21);
}

// P1 raises to 30, P2 (small blind) folds, P3 calls: pot 30 + 5 + 30 = 65. On the flop P3 bets 50 and P1 folds.
// P3's 50 is unmatched and returns; P3 takes the 65 pot. P3: 1000 - 80 + 65 + 50 = 1035. P1 970, P2 995.
TEST(GameScenarioTest, RaisesCallsAndABetThatEveryoneFoldsToAreSettledExactly)
{
    GameEngine engine = makeGame({"Ac 8d", "3c 5d", "Th Td"}, "2c 7d 9h Jc 4s");
    ASSERT_TRUE(engine.startHand());
    act(engine, 1, Raise{ChipAmount(30)});
    act(engine, 2, Fold{});
    act(engine, 3, Call{});
    ASSERT_EQ(engine.phase(), GamePhase::Flop);
    ASSERT_EQ(engine.currentPlayer(), PlayerId(3));
    act(engine, 3, Bet{ChipAmount(50)});

    const auto events = act(engine, 1, Fold{});

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(chips(engine, 1), 970);
    EXPECT_EQ(chips(engine, 2), 995);
    EXPECT_EQ(chips(engine, 3), 1035);
    EXPECT_EQ(eventsOf<UncalledBetReturned>(events)[0].amount, ChipAmount(50));
}

// Heads-up all-in with aces against kings and a harmless board: the winner takes all 2000 and the
// loser is eliminated, ending the session.
TEST(GameScenarioTest, AnAllInLossEliminatesThePlayerAndEndsTheSession)
{
    GameEngine engine = makeGame({"As Ah", "Kd Kc"}, "2s 7d 9h Jc 4d");
    ASSERT_TRUE(engine.startHand());
    act(engine, 1, AllIn{});

    const auto events = act(engine, 2, Call{});

    EXPECT_EQ(chips(engine, 1), 2000);
    EXPECT_EQ(chips(engine, 2), 0);
    EXPECT_EQ(engine.publicView().players[1].seatStatus, SeatStatus::Eliminated);
    EXPECT_EQ(eventsOf<PlayerEliminated>(events).size(), 1U);
    EXPECT_EQ(eventsOf<CommunityCardsRevealed>(events).size(), 3U);   // the board runs out
    EXPECT_TRUE(engine.isSessionOver());
}

// The board holds K Q J T of spades. With Hold'em rules, As alone makes a royal flush. In Omaha a hand must use
// exactly two hole cards, and P1 has no second spade, so P1 only has ace high; P2's pair of nines wins.
// Omaha pot-limit, checked down: 20 to the winner. The same cards in Hold'em give the pot to P1.
TEST(GameScenarioTest, OmahaMustUseExactlyTwoHoleCardsWhereHoldemWouldNot)
{
    GameEngine omaha = makeGame({"As 2h 3c 5d", "9h 9d 2c 2d"}, "Ks Qs Js Ts 4d", {}, GameVariant::Omaha);
    ASSERT_TRUE(omaha.startHand());
    playPassively(omaha);
    EXPECT_EQ(chips(omaha, 1), 990);
    EXPECT_EQ(chips(omaha, 2), 1010);

    GameEngine holdem = makeGame({"As 2h", "9h 9d"}, "Ks Qs Js Ts 4d");
    ASSERT_TRUE(holdem.startHand());
    playPassively(holdem);
    EXPECT_EQ(chips(holdem, 1), 1010);
    EXPECT_EQ(chips(holdem, 2), 990);
}

// Two hands from two stacked decks. After hand 1 the button moves to P2, so P3 is first to be dealt in
// hand 2 (the seat left of the dealer), which the stacked deck accounts for.
TEST(GameScenarioTest, TheSecondHandUsesTheSecondStackedDeckAndTheMovedButton)
{
    const auto deck1 = handDeck({"Ah Kh", "9c 9d", "2c 3d"}, "Qh 7h 2h 3s 4d", 0);
    const auto deck2 = handDeck({"Ks Kd", "Qs Qd", "Js Jd"}, "2c 5d 8h 9c Tc", 1);
    GameEngine engine = GameEngine::create(GameConfig{},
                                           {{PlayerId(1), "P1"}, {PlayerId(2), "P2"}, {PlayerId(3), "P3"}},
                                           std::make_unique<StackedRandomProvider>(std::vector{deck1, deck2}))
                            .value();
    ASSERT_TRUE(engine.startHand());
    act(engine, 1, Fold{});
    act(engine, 2, Fold{});
    ASSERT_EQ(engine.phase(), GamePhase::Completed);

    ASSERT_TRUE(engine.startHand());

    EXPECT_EQ(engine.playerView(PlayerId(1)).value().holeCards, cards("Ks Kd"));
    EXPECT_EQ(engine.playerView(PlayerId(2)).value().holeCards, cards("Qs Qd"));
    EXPECT_EQ(engine.playerView(PlayerId(3)).value().holeCards, cards("Js Jd"));
    EXPECT_TRUE(engine.publicView().players[1].isDealer);
}

TEST(EngineCreateBuyInTest, APlayerMayHaveAnOwnBuyInButNeverZero)
{
    std::vector<PlayerRegistration> players{{PlayerId(1), "P1"}, {PlayerId(2), "P2"}};
    players[1].startingChips = ChipAmount(250);
    auto engine = GameEngine::create(GameConfig{}, players, std::make_unique<StackedRandomProvider>(std::vector<std::vector<poker::domain::Card>>{}));
    ASSERT_TRUE(engine);
    EXPECT_EQ(engine.value().publicView().players[0].chips, ChipAmount(1000));
    EXPECT_EQ(engine.value().publicView().players[1].chips, ChipAmount(250));

    players[0].startingChips = ChipAmount(0);
    const auto broke = GameEngine::create(GameConfig{}, players, std::make_unique<StackedRandomProvider>(std::vector<std::vector<poker::domain::Card>>{}));
    ASSERT_FALSE(broke);
    EXPECT_EQ(broke.error(), EngineError::InvalidStartingChips);
}
