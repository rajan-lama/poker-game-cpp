#include "poker/common/SeededRandomProvider.hpp"
#include "poker/domain/Deck.hpp"
#include "poker/engine/GameEngine.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <string>
#include <variant>

using namespace poker::engine;
using poker::common::SeededRandomProvider;
using poker::domain::Card;
using poker::domain::ChipAmount;
using poker::domain::Deck;
using poker::domain::GameConfig;
using poker::domain::GameVariant;
using poker::domain::HandStatus;
using poker::domain::PlayerId;

namespace
{
    constexpr std::uint64_t SEED = 4242;

    std::vector<PlayerRegistration> registrations(std::size_t count)
    {
        std::vector<PlayerRegistration> out;
        for (std::size_t i = 1; i <= count; ++i)
        {
            out.push_back({PlayerId(static_cast<std::uint32_t>(i)), "P" + std::to_string(i)});
        }
        return out;
    }

    GameEngine makeEngine(std::size_t players, GameVariant variant = GameVariant::TexasHoldem,
                          std::uint64_t seed = SEED, GameConfig config = {})
    {
        config.variant = variant;
        config.bettingStructure = GameConfig::defaultsFor(variant).bettingStructure;
        auto engine = GameEngine::create(config, registrations(players), std::make_unique<SeededRandomProvider>(seed));
        EXPECT_TRUE(engine);
        return std::move(engine).value();
    }

    PlayerId id(std::uint32_t n) { return PlayerId(n); }

    /// The cards of consecutive decks as an independent run of the same seeded provider would shuffle them.
    std::vector<std::vector<Card>> shuffledDecks(std::uint64_t seed, std::size_t count)
    {
        SeededRandomProvider random(seed);
        std::vector<std::vector<Card>> decks;
        for (std::size_t i = 0; i < count; ++i)
        {
            Deck deck;
            deck.shuffle(random);
            std::vector<Card> cards;
            while (auto card = deck.drawCard()) { cards.push_back(card.value()); }
            decks.push_back(std::move(cards));
        }
        return decks;
    }

    std::vector<Card> holeCards(const GameEngine& engine, std::uint32_t player)
    {
        return engine.playerView(id(player)).value().holeCards;
    }

    template <typename T>
    std::vector<T> eventsOf(const GameEngine::Events& events)
    {
        std::vector<T> out;
        for (const GameEvent& event : events)
        {
            if (const T* payload = std::get_if<T>(&event.data)) { out.push_back(*payload); }
        }
        return out;
    }

    GameEngine::Events mustSucceed(poker::common::Result<GameEngine::Events, EngineError> result)
    {
        EXPECT_TRUE(result);
        return result ? std::move(result).value() : GameEngine::Events{};
    }

    GameEngine::Events start(GameEngine& engine) { return mustSucceed(engine.startHand()); }
    GameEngine::Events advance(GameEngine& engine) { return mustSucceed(engine.advancePhase()); }
    GameEngine::Events fold(GameEngine& engine, std::uint32_t player)
    {
        return mustSucceed(engine.processAction({id(player), Fold{}}));
    }

    void playToCompletion(GameEngine& engine)
    {
        while (engine.phase() != GamePhase::Completed) { advance(engine); }
    }

    std::size_t seatOfPlayer(const PublicGameView& view, PlayerId player)
    {
        for (std::size_t i = 0; i < view.players.size(); ++i)
        {
            if (view.players[i].id == player) { return i; }
        }
        return view.players.size();
    }

    ChipAmount totalChips(const GameEngine& engine)
    {
        std::int64_t total = 0;
        for (const auto& p : engine.publicView().players) { total += p.chips.value(); }
        return ChipAmount(total);
    }
}

// ---------------------------------------------------------------- creation

TEST(GameEngineCreateTest, StartsWaitingWithEveryPlayerHoldingTheStartingStack)
{
    GameConfig config;
    config.startingChips = ChipAmount(500);
    const GameEngine engine = makeEngine(4, GameVariant::TexasHoldem, SEED, config);

    const auto view = engine.publicView();
    EXPECT_EQ(engine.phase(), GamePhase::Waiting);
    EXPECT_EQ(engine.handNumber(), 0U);
    EXPECT_FALSE(engine.currentPlayer().has_value());
    EXPECT_FALSE(engine.isSessionOver());
    ASSERT_EQ(view.players.size(), 4U);
    for (const auto& player : view.players)
    {
        EXPECT_EQ(player.chips, ChipAmount(500));
        EXPECT_EQ(player.cardCount, 0U);
        EXPECT_EQ(player.handStatus, HandStatus::Active);
    }
}

TEST(GameEngineCreateTest, RejectsAnInvalidConfig)
{
    GameConfig config;
    config.minPlayers = 1;

    const auto result = GameEngine::create(config, registrations(3), std::make_unique<SeededRandomProvider>(1));

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EngineError::InvalidConfig);
}

TEST(GameEngineCreateTest, FiveCardDrawIsNotSupportedYet)
{
    const auto result = GameEngine::create(GameConfig::defaultsFor(GameVariant::FiveCardDraw), registrations(3),
                                           std::make_unique<SeededRandomProvider>(1));

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EngineError::UnsupportedVariant);
}

TEST(GameEngineCreateTest, EnforcesPlayerCountLimits)
{
    const auto one = GameEngine::create(GameConfig{}, registrations(1), std::make_unique<SeededRandomProvider>(1));
    const auto ten = GameEngine::create(GameConfig{}, registrations(10), std::make_unique<SeededRandomProvider>(1));
    GameConfig small;
    small.maxPlayers = 4;
    const auto five = GameEngine::create(small, registrations(5), std::make_unique<SeededRandomProvider>(1));

    EXPECT_EQ(one.error(), EngineError::InvalidPlayerCount);
    EXPECT_EQ(ten.error(), EngineError::InvalidPlayerCount);
    EXPECT_EQ(five.error(), EngineError::InvalidPlayerCount);
}

TEST(GameEngineCreateTest, AcceptsTwoAndNinePlayers)
{
    EXPECT_TRUE(GameEngine::create(GameConfig{}, registrations(2), std::make_unique<SeededRandomProvider>(1)));
    EXPECT_TRUE(GameEngine::create(GameConfig{}, registrations(9), std::make_unique<SeededRandomProvider>(1)));
}

TEST(GameEngineCreateTest, RejectsDuplicatePlayerIds)
{
    auto players = registrations(3);
    players[2].id = players[0].id;

    const auto result = GameEngine::create(GameConfig{}, players, std::make_unique<SeededRandomProvider>(1));

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EngineError::DuplicatePlayerId);
}

TEST(GameEngineCreateTest, RejectsEmptyPlayerNames)
{
    auto players = registrations(3);
    players[1].name.clear();

    const auto result = GameEngine::create(GameConfig{}, players, std::make_unique<SeededRandomProvider>(1));

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EngineError::InvalidPlayerName);
}

TEST(GameEngineCreateTest, RejectsADealerSeatBeyondTheTable)
{
    GameConfig config;
    config.dealerStartingSeat = 3;

    const auto result = GameEngine::create(config, registrations(3), std::make_unique<SeededRandomProvider>(1));

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EngineError::InvalidDealerSeat);
}

TEST(GameEngineCreateTest, RequiresARandomProvider)
{
    const auto result = GameEngine::create(GameConfig{}, registrations(3), nullptr);

    ASSERT_FALSE(result);
}

// ---------------------------------------------------------------- starting a hand

TEST(GameEngineStartHandTest, HoldemPlayersReceiveTwoCardsAndOmahaPlayersFour)
{
    GameEngine holdem = makeEngine(4, GameVariant::TexasHoldem);
    GameEngine omaha = makeEngine(4, GameVariant::Omaha);
    start(holdem);
    start(omaha);

    for (std::uint32_t p = 1; p <= 4; ++p)
    {
        EXPECT_EQ(holeCards(holdem, p).size(), 2U);
        EXPECT_EQ(holeCards(omaha, p).size(), 4U);
    }
}

TEST(GameEngineStartHandTest, EnterPreFlopOnHandOne)
{
    GameEngine engine = makeEngine(4);

    start(engine);

    EXPECT_EQ(engine.phase(), GamePhase::PreFlop);
    EXPECT_EQ(engine.handNumber(), 1U);
    EXPECT_TRUE(engine.publicView().communityCards.empty());
}

TEST(GameEngineStartHandTest, CardsComeFromTheSeededDeckInTableOrder)
{
    // Dealer is seat 0, so dealing starts with seat 1 and ends with the dealer.
    GameEngine engine = makeEngine(4);
    start(engine);
    const auto deck = shuffledDecks(SEED, 1)[0];

    const std::size_t dealOrder[] = {1, 2, 3, 0};
    for (std::size_t position = 0; position < 4; ++position)
    {
        const auto cards = holeCards(engine, static_cast<std::uint32_t>(dealOrder[position] + 1));
        EXPECT_EQ(cards[0], deck[position]) << "first card of seat " << dealOrder[position];
        EXPECT_EQ(cards[1], deck[position + 4]) << "second card of seat " << dealOrder[position];
    }
}

TEST(GameEngineStartHandTest, NoCardIsDealtTwice)
{
    GameEngine engine = makeEngine(9, GameVariant::Omaha);
    start(engine);

    std::set<std::string> seen;
    std::size_t total = 0;
    for (std::uint32_t p = 1; p <= 9; ++p)
    {
        for (const Card& card : holeCards(engine, p)) { seen.insert(card.toString()); ++total; }
    }

    EXPECT_EQ(total, 36U);
    EXPECT_EQ(seen.size(), 36U);
}

TEST(GameEngineStartHandTest, SameSeedGivesTheSameDeal)
{
    GameEngine first = makeEngine(5, GameVariant::TexasHoldem, 77);
    GameEngine second = makeEngine(5, GameVariant::TexasHoldem, 77);
    start(first);
    start(second);

    for (std::uint32_t p = 1; p <= 5; ++p)
    {
        EXPECT_EQ(holeCards(first, p), holeCards(second, p));
    }
}

TEST(GameEngineStartHandTest, FirstHandPlacesTheButtonOnSeatZeroAndBlindsNextToIt)
{
    GameEngine engine = makeEngine(4);
    start(engine);

    const auto view = engine.publicView();
    EXPECT_TRUE(view.players[0].isDealer);
    EXPECT_TRUE(view.players[1].isSmallBlind);
    EXPECT_TRUE(view.players[2].isBigBlind);
    EXPECT_EQ(engine.currentPlayer(), id(4));   // left of the big blind
}

TEST(GameEngineStartHandTest, ThreeHandedTheDealerActsFirstPreFlop)
{
    GameEngine engine = makeEngine(3);
    start(engine);

    EXPECT_EQ(engine.currentPlayer(), id(1));
}

TEST(GameEngineStartHandTest, HeadsUpTheDealerIsTheSmallBlindAndActsFirst)
{
    GameEngine engine = makeEngine(2);
    const auto events = start(engine);

    const auto view = engine.publicView();
    EXPECT_TRUE(view.players[0].isDealer);
    EXPECT_TRUE(view.players[0].isSmallBlind);
    EXPECT_TRUE(view.players[1].isBigBlind);
    EXPECT_EQ(engine.currentPlayer(), id(1));
    const auto started = eventsOf<HandStarted>(events).front();
    EXPECT_EQ(started.dealer, id(1));
    EXPECT_EQ(started.smallBlind, id(1));
    EXPECT_EQ(started.bigBlind, id(2));
}

TEST(GameEngineStartHandTest, ConfiguredDealerSeatReceivesTheFirstButton)
{
    GameConfig config;
    config.dealerStartingSeat = 2;
    GameEngine engine = makeEngine(4, GameVariant::TexasHoldem, SEED, config);
    start(engine);

    const auto view = engine.publicView();
    EXPECT_TRUE(view.players[2].isDealer);
    EXPECT_TRUE(view.players[3].isSmallBlind);
    EXPECT_TRUE(view.players[0].isBigBlind);
    EXPECT_EQ(engine.currentPlayer(), id(2));
}

TEST(GameEngineStartHandTest, EventsAreProducedInOrder)
{
    GameEngine engine = makeEngine(3);
    const auto events = start(engine);

    ASSERT_GE(events.size(), 8U);
    EXPECT_TRUE(std::holds_alternative<HandStarted>(events[0].data));
    const auto phase1 = std::get<PhaseChanged>(events[1].data);
    const auto phase2 = std::get<PhaseChanged>(events[2].data);
    EXPECT_EQ(phase1.from, GamePhase::Waiting);
    EXPECT_EQ(phase1.to, GamePhase::Starting);
    EXPECT_EQ(phase2.to, GamePhase::Dealing);
    EXPECT_TRUE(std::holds_alternative<PrivateCardsDealt>(events[3].data));
    EXPECT_TRUE(std::holds_alternative<PrivateCardsDealt>(events[5].data));
    const auto phase3 = std::get<PhaseChanged>(events[6].data);
    EXPECT_EQ(phase3.to, GamePhase::PreFlop);
    EXPECT_TRUE(std::holds_alternative<PlayerToAct>(events[7].data));
}

TEST(GameEngineStartHandTest, HoleCardsAreAddressedToTheirOwnerOnly)
{
    GameEngine engine = makeEngine(4);
    const auto events = start(engine);

    std::size_t privateEvents = 0;
    for (const GameEvent& event : events)
    {
        if (const auto* dealt = std::get_if<PrivateCardsDealt>(&event.data))
        {
            ++privateEvents;
            EXPECT_FALSE(event.isPublic());
            EXPECT_EQ(*event.recipient, dealt->player);
            EXPECT_TRUE(event.isVisibleTo(dealt->player));
            for (std::uint32_t other = 1; other <= 4; ++other)
            {
                if (id(other) != dealt->player) { EXPECT_FALSE(event.isVisibleTo(id(other))); }
            }
            EXPECT_EQ(dealt->cards, holeCards(engine, dealt->player.value()));
        }
        else
        {
            EXPECT_TRUE(event.isPublic());
        }
    }
    EXPECT_EQ(privateEvents, 4U);
}

TEST(GameEngineStartHandTest, StartingWhileAHandIsInProgressFailsWithoutChangingState)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    const auto cardsBefore = holeCards(engine, 1);

    const auto result = engine.startHand();

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EngineError::InvalidPhase);
    EXPECT_EQ(engine.handNumber(), 1U);
    EXPECT_EQ(engine.phase(), GamePhase::PreFlop);
    EXPECT_EQ(holeCards(engine, 1), cardsBefore);
}

TEST(GameEngineStartHandTest, NinePlayersAreDealtEighteenCards)
{
    GameEngine engine = makeEngine(9);
    start(engine);

    std::set<std::string> seen;
    for (std::uint32_t p = 1; p <= 9; ++p)
    {
        for (const Card& card : holeCards(engine, p)) { seen.insert(card.toString()); }
    }
    EXPECT_EQ(seen.size(), 18U);
    EXPECT_EQ(engine.currentPlayer(), id(4));   // seat 3, left of the big blind at seat 2
}

// ---------------------------------------------------------------- the next hand

TEST(GameEngineNextHandTest, TheButtonMovesAndPlayersAreResetForTheNextHand)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    const auto firstCards = holeCards(engine, 2);
    fold(engine, 4);
    fold(engine, 1);
    playToCompletion(engine);   // seat 2 left as the only contender -> early end
    ASSERT_EQ(engine.phase(), GamePhase::Completed);

    start(engine);

    const auto view = engine.publicView();
    EXPECT_EQ(engine.handNumber(), 2U);
    EXPECT_TRUE(view.players[1].isDealer);
    EXPECT_TRUE(view.players[2].isSmallBlind);
    EXPECT_TRUE(view.players[3].isBigBlind);
    EXPECT_TRUE(view.communityCards.empty());
    for (const auto& player : view.players)
    {
        EXPECT_EQ(player.handStatus, HandStatus::Active);
        EXPECT_EQ(player.cardCount, 2U);
    }
    EXPECT_NE(holeCards(engine, 2), firstCards);
}

TEST(GameEngineNextHandTest, SecondHandUsesTheNextShuffleOfTheSameProvider)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    advance(engine); advance(engine); advance(engine);   // flop, turn, river
    playToCompletion(engine);
    start(engine);
    const auto deck = shuffledDecks(SEED, 2)[1];

    // Dealer is now seat 1, so dealing starts at seat 2, then 0, then 1.
    EXPECT_EQ(holeCards(engine, 3)[0], deck[0]);
    EXPECT_EQ(holeCards(engine, 1)[0], deck[1]);
    EXPECT_EQ(holeCards(engine, 2)[0], deck[2]);
}

TEST(GameEngineNextHandTest, TheButtonVisitsEveryPlayerOverSeveralHands)
{
    GameEngine engine = makeEngine(3);
    std::vector<std::size_t> dealerSeats;
    for (int hand = 0; hand < 4; ++hand)
    {
        start(engine);
        const auto view = engine.publicView();
        for (std::size_t i = 0; i < view.players.size(); ++i)
        {
            if (view.players[i].isDealer) { dealerSeats.push_back(i); }
        }
        playToCompletion(engine);
    }

    EXPECT_EQ(dealerSeats, (std::vector<std::size_t>{0, 1, 2, 0}));
}

// ---------------------------------------------------------------- phases and community cards

TEST(GameEnginePhaseTest, ADeepHandVisitsEveryPhaseInOrder)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    std::vector<GamePhase> phases{engine.phase()};

    while (engine.phase() != GamePhase::Completed)
    {
        advance(engine);
        phases.push_back(engine.phase());
    }

    const std::vector<GamePhase> expected{GamePhase::PreFlop, GamePhase::Flop, GamePhase::Turn, GamePhase::River,
                                          GamePhase::Showdown, GamePhase::Settlement, GamePhase::Completed};
    EXPECT_EQ(phases, expected);
}

TEST(GameEnginePhaseTest, CommunityCardsAreRevealedThreeThenOneThenOne)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    const auto deck = shuffledDecks(SEED, 1)[0];
    const std::size_t afterHoleCards = 8;

    const auto flop = eventsOf<CommunityCardsRevealed>(advance(engine));
    ASSERT_EQ(flop.size(), 1U);
    EXPECT_EQ(flop[0].cards, (std::vector<Card>{deck[afterHoleCards + 1], deck[afterHoleCards + 2], deck[afterHoleCards + 3]}));

    const auto turn = eventsOf<CommunityCardsRevealed>(advance(engine));
    EXPECT_EQ(turn[0].cards, (std::vector<Card>{deck[afterHoleCards + 5]}));    // one burn, then the card

    const auto river = eventsOf<CommunityCardsRevealed>(advance(engine));
    EXPECT_EQ(river[0].cards, (std::vector<Card>{deck[afterHoleCards + 7]}));

    EXPECT_EQ(engine.publicView().communityCards.size(), 5U);
}

TEST(GameEnginePhaseTest, BoardGrowsFromZeroToFive)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    std::vector<std::size_t> sizes{engine.publicView().communityCards.size()};

    for (int i = 0; i < 3; ++i)
    {
        advance(engine);
        sizes.push_back(engine.publicView().communityCards.size());
    }

    EXPECT_EQ(sizes, (std::vector<std::size_t>{0, 3, 4, 5}));
}

TEST(GameEnginePhaseTest, NoCardAppearsTwiceAcrossHandsAndBoard)
{
    GameEngine engine = makeEngine(9, GameVariant::Omaha);
    start(engine);
    advance(engine); advance(engine); advance(engine);

    std::set<std::string> seen;
    std::size_t total = 0;
    for (std::uint32_t p = 1; p <= 9; ++p)
    {
        for (const Card& card : holeCards(engine, p)) { seen.insert(card.toString()); ++total; }
    }
    for (const Card& card : engine.publicView().communityCards) { seen.insert(card.toString()); ++total; }

    EXPECT_EQ(total, 41U);
    EXPECT_EQ(seen.size(), 41U);
}

TEST(GameEnginePhaseTest, PostFlopActionStartsLeftOfTheDealer)
{
    GameEngine engine = makeEngine(4);
    start(engine);

    advance(engine);   // flop

    EXPECT_EQ(engine.currentPlayer(), id(2));
}

TEST(GameEnginePhaseTest, HeadsUpTheBigBlindActsFirstAfterTheFlop)
{
    GameEngine engine = makeEngine(2);
    start(engine);

    advance(engine);

    EXPECT_EQ(engine.currentPlayer(), id(2));
}

TEST(GameEnginePhaseTest, PostFlopActionSkipsFoldedPlayers)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    fold(engine, 4);   // first to act pre-flop
    fold(engine, 1);   // next
    // Players 2 and 3 remain; they are the small and big blind.

    advance(engine);

    EXPECT_EQ(engine.currentPlayer(), id(2));
}

TEST(GameEnginePhaseTest, ShowdownRevealsEveryRemainingHandOnly)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    fold(engine, 4);
    advance(engine); advance(engine); advance(engine);   // flop, turn, river

    const auto beforeShowdown = engine.publicView();
    EXPECT_TRUE(std::all_of(beforeShowdown.players.begin(), beforeShowdown.players.end(),
                            [](const auto& p) { return !p.revealedCards.has_value(); }));

    const auto events = advance(engine);   // showdown

    const auto showdown = eventsOf<ShowdownStarted>(events);
    ASSERT_EQ(showdown.size(), 1U);
    ASSERT_EQ(showdown[0].hands.size(), 3U);
    for (const RevealedHand& hand : showdown[0].hands)
    {
        EXPECT_NE(hand.player, id(4));   // the folded player stays hidden
        EXPECT_EQ(hand.cards, holeCards(engine, hand.player.value()));
    }
    const auto view = engine.publicView();
    EXPECT_FALSE(view.players[3].revealedCards.has_value());
    EXPECT_TRUE(view.players[0].revealedCards.has_value());
    EXPECT_FALSE(engine.currentPlayer().has_value());
}

TEST(GameEnginePhaseTest, CompletingTheHandReportsItAndEndsTheTurn)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    for (int i = 0; i < 5; ++i) { advance(engine); }   // flop, turn, river, showdown, settlement

    const auto events = advance(engine);

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    ASSERT_EQ(eventsOf<HandCompleted>(events).size(), 1U);
    EXPECT_EQ(eventsOf<HandCompleted>(events)[0].handNumber, 1U);
}

TEST(GameEnginePhaseTest, AdvancingIsRejectedWhenNoHandIsRunning)
{
    GameEngine engine = makeEngine(3);

    EXPECT_EQ(engine.advancePhase().error(), EngineError::InvalidPhase);   // Waiting

    start(engine);
    playToCompletion(engine);
    EXPECT_EQ(engine.advancePhase().error(), EngineError::InvalidPhase);   // Completed
}

// ---------------------------------------------------------------- actions

TEST(GameEngineActionTest, ActionsAreRejectedBeforeAHandStarts)
{
    GameEngine engine = makeEngine(3);

    const auto result = engine.processAction({id(1), Fold{}});

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EngineError::InvalidPhase);
}

TEST(GameEngineActionTest, FoldingMarksThePlayerAndPassesTheTurn)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    ASSERT_EQ(engine.currentPlayer(), id(4));

    const auto events = fold(engine, 4);

    EXPECT_EQ(eventsOf<PlayerFolded>(events).front().player, id(4));
    EXPECT_EQ(eventsOf<PlayerToAct>(events).front().player, id(1));
    EXPECT_EQ(engine.currentPlayer(), id(1));
    EXPECT_EQ(engine.publicView().players[3].handStatus, HandStatus::Folded);
}

TEST(GameEngineActionTest, ActingOutOfTurnIsRejectedWithoutChangingState)
{
    GameEngine engine = makeEngine(4);
    start(engine);

    const auto result = engine.processAction({id(2), Fold{}});

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EngineError::NotPlayersTurn);
    EXPECT_EQ(engine.currentPlayer(), id(4));
    EXPECT_EQ(engine.publicView().players[1].handStatus, HandStatus::Active);
}

TEST(GameEngineActionTest, UnknownPlayersAreRejected)
{
    GameEngine engine = makeEngine(3);
    start(engine);

    EXPECT_EQ(engine.processAction({id(99), Fold{}}).error(), EngineError::UnknownPlayer);
}

TEST(GameEngineActionTest, AFoldedPlayerCannotActAgain)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    fold(engine, 4);

    const auto result = engine.processAction({id(4), Fold{}});

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EngineError::PlayerCannotAct);
}

TEST(GameEngineActionTest, BettingActionsAreNotSupportedYetAndLeaveStateUnchanged)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    const PlayerId actor = *engine.currentPlayer();

    const std::vector<ActionKind> unsupported{Check{}, Call{}, Bet{ChipAmount(10)}, Raise{ChipAmount(30)}, AllIn{}};
    for (const ActionKind& kind : unsupported)
    {
        const auto result = engine.processAction({actor, kind});
        ASSERT_FALSE(result);
        EXPECT_EQ(result.error(), EngineError::UnsupportedAction);
    }
    EXPECT_EQ(engine.currentPlayer(), actor);
    EXPECT_EQ(totalChips(engine), ChipAmount(3000));
}

TEST(GameEngineActionTest, TurnsFollowTheTableAndSkipFoldedPlayers)
{
    GameEngine engine = makeEngine(5);
    start(engine);   // actor order pre-flop: 4, 5, 1, 2, 3
    std::vector<PlayerId> order;
    order.push_back(*engine.currentPlayer());
    fold(engine, 4); order.push_back(*engine.currentPlayer());
    fold(engine, 5); order.push_back(*engine.currentPlayer());
    fold(engine, 1); order.push_back(*engine.currentPlayer());

    EXPECT_EQ(order, (std::vector<PlayerId>{id(4), id(5), id(1), id(2)}));
}

// ---------------------------------------------------------------- early termination

TEST(GameEngineEarlyEndTest, WhenAllButOneFoldTheHandEndsWithoutShowdown)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    fold(engine, 1);

    const auto events = fold(engine, 2);   // player 3 is the last contender

    ASSERT_EQ(eventsOf<HandEndedWithoutShowdown>(events).size(), 1U);
    EXPECT_EQ(eventsOf<HandEndedWithoutShowdown>(events)[0].winner, id(3));
    EXPECT_EQ(engine.phase(), GamePhase::Settlement);
    EXPECT_FALSE(engine.currentPlayer().has_value());
    EXPECT_TRUE(engine.publicView().communityCards.empty());
}

TEST(GameEngineEarlyEndTest, TheWinnersCardsAreNotRevealed)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    fold(engine, 1);
    fold(engine, 2);
    playToCompletion(engine);

    for (const auto& player : engine.publicView().players)
    {
        EXPECT_FALSE(player.revealedCards.has_value());
    }
}

TEST(GameEngineEarlyEndTest, NoFurtherActionsOrDealingAreAcceptedAfterwards)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    fold(engine, 1);
    fold(engine, 2);

    EXPECT_EQ(engine.processAction({id(3), Fold{}}).error(), EngineError::InvalidPhase);
    EXPECT_EQ(engine.startHand().error(), EngineError::InvalidPhase);

    const auto events = advance(engine);   // settlement -> completed
    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(eventsOf<HandCompleted>(events).size(), 1U);
    EXPECT_EQ(engine.processAction({id(3), Fold{}}).error(), EngineError::InvalidPhase);
}

TEST(GameEngineEarlyEndTest, HeadsUpOneFoldEndsTheHand)
{
    GameEngine engine = makeEngine(2);
    start(engine);

    const auto events = fold(engine, 1);

    EXPECT_EQ(eventsOf<HandEndedWithoutShowdown>(events)[0].winner, id(2));
    EXPECT_EQ(engine.phase(), GamePhase::Settlement);
}

TEST(GameEngineEarlyEndTest, FoldsAfterTheFlopAlsoEndTheHandEarly)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    advance(engine);   // flop; player 2 acts first
    ASSERT_EQ(engine.currentPlayer(), id(2));
    fold(engine, 2);

    const auto events = fold(engine, 3);

    EXPECT_EQ(eventsOf<HandEndedWithoutShowdown>(events)[0].winner, id(1));
    EXPECT_EQ(engine.phase(), GamePhase::Settlement);
    EXPECT_EQ(engine.publicView().communityCards.size(), 3U);
}

// ---------------------------------------------------------------- privacy and views

TEST(GameEnginePrivacyTest, PublicViewNeverContainsHoleCardsDuringPlay)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    advance(engine);

    const auto view = engine.publicView();
    for (const auto& player : view.players)
    {
        EXPECT_EQ(player.cardCount, 2U);
        EXPECT_FALSE(player.revealedCards.has_value());
    }
}

TEST(GameEnginePrivacyTest, PlayerViewContainsOnlyTheViewersOwnCards)
{
    GameEngine engine = makeEngine(4);
    start(engine);

    const auto view = engine.playerView(id(3)).value();

    EXPECT_EQ(view.viewer, id(3));
    EXPECT_EQ(view.holeCards.size(), 2U);
    for (const auto& player : view.publicView.players)
    {
        EXPECT_FALSE(player.revealedCards.has_value());
    }
    for (std::uint32_t other : {1U, 2U, 4U})
    {
        for (const Card& card : holeCards(engine, other))
        {
            EXPECT_EQ(std::count(view.holeCards.begin(), view.holeCards.end(), card), 0);
        }
    }
}

TEST(GameEnginePrivacyTest, PlayerViewOfAnUnknownPlayerIsAnError)
{
    GameEngine engine = makeEngine(3);

    const auto result = engine.playerView(id(42));

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), EngineError::UnknownPlayer);
}

TEST(GameEnginePrivacyTest, EveryPublicEventIsFreeOfHoleCardsExceptTheShowdownReveal)
{
    GameEngine engine = makeEngine(3);
    GameEngine::Events all = start(engine);
    for (int i = 0; i < 6; ++i)
    {
        auto events = advance(engine);
        all.insert(all.end(), events.begin(), events.end());
    }

    for (const GameEvent& event : all)
    {
        if (std::holds_alternative<PrivateCardsDealt>(event.data)) { EXPECT_FALSE(event.isPublic()); }
        else if (!std::holds_alternative<ShowdownStarted>(event.data)) { EXPECT_TRUE(event.isPublic()); }
    }
}

// ---------------------------------------------------------------- invariants

TEST(GameEngineInvariantTest, ChipsAreNeverCreatedOrDestroyedByTheLifecycle)
{
    GameEngine engine = makeEngine(6);
    const ChipAmount initial = totalChips(engine);

    for (int hand = 0; hand < 3; ++hand)
    {
        start(engine);
        EXPECT_EQ(totalChips(engine), initial);
        fold(engine, static_cast<std::uint32_t>(engine.currentPlayer()->value()));
        playToCompletion(engine);
        EXPECT_EQ(totalChips(engine), initial);
    }
}

TEST(GameEngineInvariantTest, DealersSeatNeverHoldsAnInvalidPlayer)
{
    GameEngine engine = makeEngine(7);
    start(engine);

    const auto view = engine.publicView();
    EXPECT_EQ(std::count_if(view.players.begin(), view.players.end(), [](const auto& p) { return p.isDealer; }), 1);
    EXPECT_EQ(std::count_if(view.players.begin(), view.players.end(), [](const auto& p) { return p.isSmallBlind; }), 1);
    EXPECT_EQ(std::count_if(view.players.begin(), view.players.end(), [](const auto& p) { return p.isBigBlind; }), 1);
    EXPECT_EQ(seatOfPlayer(view, *engine.currentPlayer()), 3U);
}
