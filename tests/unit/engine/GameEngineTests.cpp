#include "poker/common/SeededRandomProvider.hpp"
#include "poker/domain/Deck.hpp"
#include "poker/engine/GameEngine.hpp"
#include "poker/evaluation/HandComparator.hpp"
#include "poker/evaluation/ShowdownEvaluator.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>
#include <string>
#include <variant>

using namespace poker::engine;
using poker::common::SeededRandomProvider;
using poker::domain::BettingStructure;
using poker::domain::Card;
using poker::domain::ChipAmount;
using poker::domain::Deck;
using poker::domain::GameConfig;
using poker::domain::GameVariant;
using poker::domain::HandStatus;
using poker::domain::PlayerId;
using poker::domain::SeatStatus;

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
        if (variant != GameVariant::TexasHoldem && config.bettingStructure == BettingStructure::NoLimit)
        {
            config.bettingStructure = GameConfig::defaultsFor(variant).bettingStructure;
        }
        auto engine = GameEngine::create(config, registrations(players), std::make_unique<SeededRandomProvider>(seed));
        EXPECT_TRUE(engine);
        return std::move(engine).value();
    }

    PlayerId id(std::uint32_t n) { return PlayerId(n); }
    using Events = GameEngine::Events;

    void append(Events& all, Events more)
    {
        all.insert(all.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
    }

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
    std::vector<T> eventsOf(const Events& events)
    {
        std::vector<T> out;
        for (const GameEvent& event : events)
        {
            if (const T* payload = std::get_if<T>(&event.data)) { out.push_back(*payload); }
        }
        return out;
    }

    Events start(GameEngine& engine)
    {
        auto result = engine.startHand();
        EXPECT_TRUE(result);
        return result ? std::move(result).value() : Events{};
    }

    Events act(GameEngine& engine, std::uint32_t player, ActionKind kind)
    {
        auto result = engine.processAction({id(player), std::move(kind)});
        EXPECT_TRUE(result) << "action rejected, error " << (result ? 0 : static_cast<int>(result.error()));
        return result ? std::move(result).value() : Events{};
    }

    Events fold(GameEngine& engine, std::uint32_t player) { return act(engine, player, Fold{}); }

    /// The player to act checks if they can and otherwise calls, until `stop` returns true.
    template <typename Stop>
    Events playPassively(GameEngine& engine, Stop stop)
    {
        Events all;
        for (int guard = 0; guard < 200 && !stop(); ++guard)
        {
            const auto current = engine.currentPlayer();
            if (!current) { ADD_FAILURE() << "nobody to act while the hand is unfinished"; break; }
            const auto legal = engine.playerView(*current).value().legalActions;
            if (!legal) { ADD_FAILURE() << "the player to act has no legal actions"; break; }
            const ActionKind kind = legal->canCheck ? ActionKind{Check{}} : ActionKind{Call{}};
            append(all, act(engine, current->value(), kind));
        }
        return all;
    }

    Events checkDown(GameEngine& engine)
    {
        return playPassively(engine, [&] { return engine.phase() == GamePhase::Completed; });
    }

    Events playUntil(GameEngine& engine, GamePhase phase)
    {
        return playPassively(engine, [&] { return engine.phase() == phase; });
    }

    /// The player to act folds until the hand is over.
    Events foldDown(GameEngine& engine)
    {
        Events all;
        for (int guard = 0; guard < 20 && engine.phase() != GamePhase::Completed; ++guard)
        {
            const auto current = engine.currentPlayer();
            if (!current) { ADD_FAILURE() << "nobody to act"; break; }
            append(all, act(engine, current->value(), Fold{}));
        }
        return all;
    }

    std::size_t seatOfPlayer(const PublicGameView& view, PlayerId player)
    {
        for (std::size_t i = 0; i < view.players.size(); ++i)
        {
            if (view.players[i].id == player) { return i; }
        }
        return view.players.size();
    }

    std::int64_t chipsOf(const GameEngine& engine, std::uint32_t player)
    {
        const auto view = engine.publicView();
        return view.players[seatOfPlayer(view, id(player))].chips.value();
    }

    std::int64_t totalChipsAndPot(const GameEngine& engine)
    {
        const auto view = engine.publicView();
        std::int64_t total = view.pot.value();
        for (const auto& p : view.players) { total += p.chips.value(); }
        return total;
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

    ASSERT_EQ(events.size(), 10U);
    EXPECT_TRUE(std::holds_alternative<HandStarted>(events[0].data));
    EXPECT_EQ(std::get<PhaseChanged>(events[1].data).to, GamePhase::Starting);
    EXPECT_EQ(std::get<PhaseChanged>(events[2].data).to, GamePhase::Dealing);
    for (std::size_t i = 3; i <= 5; ++i) { EXPECT_TRUE(std::holds_alternative<PrivateCardsDealt>(events[i].data)); }
    EXPECT_EQ(std::get<PhaseChanged>(events[6].data).to, GamePhase::PreFlop);
    const auto smallBlind = std::get<ForcedBetPosted>(events[7].data);
    const auto bigBlind = std::get<ForcedBetPosted>(events[8].data);
    EXPECT_EQ(smallBlind.kind, ForcedBetKind::SmallBlind);
    EXPECT_EQ(smallBlind.player, id(2));
    EXPECT_EQ(smallBlind.amount, ChipAmount(5));
    EXPECT_EQ(bigBlind.kind, ForcedBetKind::BigBlind);
    EXPECT_EQ(bigBlind.player, id(3));
    EXPECT_EQ(bigBlind.amount, ChipAmount(10));
    EXPECT_EQ(std::get<PlayerToAct>(events[9].data).player, id(1));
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

// ---------------------------------------------------------------- blinds and antes

TEST(GameEngineBlindsTest, BlindsAreTakenFromTheStacksAndPutInThePot)
{
    GameEngine engine = makeEngine(4);
    start(engine);

    const auto view = engine.publicView();
    EXPECT_EQ(chipsOf(engine, 2), 995);
    EXPECT_EQ(chipsOf(engine, 3), 990);
    EXPECT_EQ(view.pot, ChipAmount(15));
    EXPECT_EQ(view.currentBet, ChipAmount(10));
    EXPECT_EQ(view.players[1].roundBet, ChipAmount(5));
    EXPECT_EQ(view.players[2].roundBet, ChipAmount(10));
    EXPECT_EQ(totalChipsAndPot(engine), 4000);
}

TEST(GameEngineBlindsTest, AntesAreCollectedFromEveryPlayerBeforeTheBlinds)
{
    GameConfig config;
    config.ante = ChipAmount(2);
    GameEngine engine = makeEngine(3, GameVariant::TexasHoldem, SEED, config);

    const auto events = start(engine);

    const auto forced = eventsOf<ForcedBetPosted>(events);
    ASSERT_EQ(forced.size(), 5U);
    for (std::size_t i = 0; i < 3; ++i)
    {
        EXPECT_EQ(forced[i].kind, ForcedBetKind::Ante);
        EXPECT_EQ(forced[i].amount, ChipAmount(2));
    }
    EXPECT_EQ(engine.publicView().pot, ChipAmount(6 + 15));
    EXPECT_EQ(chipsOf(engine, 1), 998);
    EXPECT_EQ(chipsOf(engine, 2), 993);
    EXPECT_EQ(chipsOf(engine, 3), 988);
}

TEST(GameEngineBlindsTest, ThePlayerToActSeesTheirLegalActions)
{
    GameEngine engine = makeEngine(3);
    start(engine);

    const auto mine = engine.playerView(id(1)).value();
    const auto other = engine.playerView(id(2)).value();

    ASSERT_TRUE(mine.legalActions.has_value());
    EXPECT_TRUE(mine.legalActions->canCall);
    EXPECT_EQ(mine.legalActions->callAmount, ChipAmount(10));
    EXPECT_EQ(mine.legalActions->minRaiseTo, ChipAmount(20));
    EXPECT_FALSE(other.legalActions.has_value());
}

TEST(GameEngineBlindsTest, PotLimitOmahaCapsTheFirstRaiseAtThePotSize)
{
    GameConfig config;
    config.bettingStructure = BettingStructure::PotLimit;
    GameEngine engine = makeEngine(3, GameVariant::Omaha, SEED, config);
    start(engine);

    const auto legal = engine.playerView(id(1)).value().legalActions;

    ASSERT_TRUE(legal.has_value());
    EXPECT_EQ(legal->maxRaiseTo, ChipAmount(35));   // 10 + pot 15 + call 10
}

TEST(GameEngineBlindsTest, FixedLimitOffersOnlyTheExactRaise)
{
    GameConfig config;
    config.bettingStructure = BettingStructure::FixedLimit;
    GameEngine engine = makeEngine(3, GameVariant::TexasHoldem, SEED, config);
    start(engine);

    const auto legal = engine.playerView(id(1)).value().legalActions;

    ASSERT_TRUE(legal.has_value());
    EXPECT_EQ(legal->minRaiseTo, ChipAmount(20));
    EXPECT_EQ(legal->maxRaiseTo, ChipAmount(20));
}

// ---------------------------------------------------------------- the next hand

TEST(GameEngineNextHandTest, TheButtonMovesAndPlayersAreResetForTheNextHand)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    const auto firstCards = holeCards(engine, 2);
    foldDown(engine);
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
        EXPECT_EQ(player.cardCount, 2U);
        EXPECT_NE(player.handStatus, HandStatus::Folded);
    }
    EXPECT_NE(holeCards(engine, 2), firstCards);
}

TEST(GameEngineNextHandTest, SecondHandUsesTheNextShuffleOfTheSameProvider)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    foldDown(engine);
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
        foldDown(engine);
    }

    EXPECT_EQ(dealerSeats, (std::vector<std::size_t>{0, 1, 2, 0}));
}

// ---------------------------------------------------------------- phases and community cards

TEST(GameEnginePhaseTest, AHandVisitsEveryPhaseInOrder)
{
    GameEngine engine = makeEngine(3);
    Events all = start(engine);
    append(all, checkDown(engine));

    std::vector<GamePhase> phases;
    for (const auto& change : eventsOf<PhaseChanged>(all)) { phases.push_back(change.to); }

    const std::vector<GamePhase> expected{GamePhase::Starting, GamePhase::Dealing, GamePhase::PreFlop, GamePhase::Flop,
                                          GamePhase::Turn, GamePhase::River, GamePhase::Showdown,
                                          GamePhase::Settlement, GamePhase::Completed};
    EXPECT_EQ(phases, expected);
}

TEST(GameEnginePhaseTest, CommunityCardsAreRevealedThreeThenOneThenOne)
{
    GameEngine engine = makeEngine(4);
    Events all = start(engine);
    append(all, checkDown(engine));
    const auto deck = shuffledDecks(SEED, 1)[0];
    const std::size_t afterHoleCards = 8;

    const auto revealed = eventsOf<CommunityCardsRevealed>(all);

    ASSERT_EQ(revealed.size(), 3U);
    EXPECT_EQ(revealed[0].cards, (std::vector<Card>{deck[afterHoleCards + 1], deck[afterHoleCards + 2], deck[afterHoleCards + 3]}));
    EXPECT_EQ(revealed[1].cards, (std::vector<Card>{deck[afterHoleCards + 5]}));   // one burn, then the card
    EXPECT_EQ(revealed[2].cards, (std::vector<Card>{deck[afterHoleCards + 7]}));
    EXPECT_EQ(engine.publicView().communityCards.size(), 5U);
}

TEST(GameEnginePhaseTest, BoardGrowsFromZeroToFive)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    std::vector<std::size_t> sizes{engine.publicView().communityCards.size()};

    for (const GamePhase phase : {GamePhase::Flop, GamePhase::Turn, GamePhase::River})
    {
        playUntil(engine, phase);
        sizes.push_back(engine.publicView().communityCards.size());
    }

    EXPECT_EQ(sizes, (std::vector<std::size_t>{0, 3, 4, 5}));
}

TEST(GameEnginePhaseTest, NoCardAppearsTwiceAcrossHandsAndBoard)
{
    GameEngine engine = makeEngine(9, GameVariant::Omaha);
    start(engine);
    checkDown(engine);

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

    playUntil(engine, GamePhase::Flop);

    EXPECT_EQ(engine.currentPlayer(), id(2));
}

TEST(GameEnginePhaseTest, HeadsUpTheBigBlindActsFirstAfterTheFlop)
{
    GameEngine engine = makeEngine(2);
    start(engine);

    playUntil(engine, GamePhase::Flop);

    EXPECT_EQ(engine.currentPlayer(), id(2));
}

TEST(GameEnginePhaseTest, PostFlopActionSkipsFoldedPlayers)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    fold(engine, 4);
    playUntil(engine, GamePhase::Flop);   // 1 and 2 call, 3 checks

    EXPECT_EQ(engine.currentPlayer(), id(2));
    act(engine, 2, Check{});
    act(engine, 3, Check{});
    EXPECT_EQ(engine.currentPlayer(), id(1));   // the folded player 4 is skipped
}

TEST(GameEnginePhaseTest, ShowdownRevealsEveryRemainingHandOnly)
{
    GameEngine engine = makeEngine(4);
    Events all = start(engine);
    append(all, fold(engine, 4));
    append(all, checkDown(engine));

    const auto showdown = eventsOf<ShowdownStarted>(all);
    ASSERT_EQ(showdown.size(), 1U);
    ASSERT_EQ(showdown[0].hands.size(), 3U);
    for (const RevealedHand& hand : showdown[0].hands)
    {
        EXPECT_NE(hand.player, id(4));   // the folded player stays hidden
        EXPECT_EQ(hand.cards, holeCards(engine, hand.player.value()));
        EXPECT_FALSE(hand.handName.empty());
    }
    const auto view = engine.publicView();
    EXPECT_FALSE(view.players[3].revealedCards.has_value());
    EXPECT_TRUE(view.players[0].revealedCards.has_value());
    EXPECT_FALSE(engine.currentPlayer().has_value());
}

TEST(GameEnginePhaseTest, HandCompletionIsReportedOnce)
{
    GameEngine engine = makeEngine(3);
    Events all = start(engine);
    append(all, checkDown(engine));

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    ASSERT_EQ(eventsOf<HandCompleted>(all).size(), 1U);
    EXPECT_EQ(eventsOf<HandCompleted>(all)[0].handNumber, 1U);
}

// ---------------------------------------------------------------- showdown results

TEST(GameEngineShowdownTest, WinnersMatchAnIndependentEvaluationOfTheSameCards)
{
    for (const GameVariant variant : {GameVariant::TexasHoldem, GameVariant::Omaha})
    {
        const auto exact = variant == GameVariant::Omaha ? poker::evaluation::ExactHoleCards{2}
                                                         : poker::evaluation::ExactHoleCards{};
        for (std::uint64_t seed = 1; seed <= 60; ++seed)
        {
            GameEngine engine = makeEngine(3, variant, seed);
            start(engine);
            checkDown(engine);   // everyone calls: the pot is 30

            const auto board = engine.publicView().communityCards;
            std::vector<poker::evaluation::HandEvaluationResult> strengths;
            for (std::uint32_t p = 1; p <= 3; ++p)
            {
                strengths.push_back(poker::evaluation::ShowdownEvaluator::evaluate(holeCards(engine, p), board, exact).value());
            }
            const auto winners = poker::evaluation::HandComparator::determineWinners(strengths);
            const std::int64_t share = 30 / static_cast<std::int64_t>(winners.size());   // 30 divides by 1, 2 and 3

            for (std::size_t i = 0; i < 3; ++i)
            {
                const bool wins = std::find(winners.begin(), winners.end(), i) != winners.end();
                EXPECT_EQ(chipsOf(engine, static_cast<std::uint32_t>(i + 1)), 990 + (wins ? share : 0))
                    << "seed " << seed << (variant == GameVariant::Omaha ? " Omaha" : " Hold'em") << " seat " << i;
            }
        }
    }
}

TEST(GameEngineShowdownTest, AllInPlayersSeeTheBoardRunOutImmediately)
{
    GameEngine engine = makeEngine(2);
    start(engine);

    Events all = act(engine, 1, AllIn{});
    append(all, act(engine, 2, Call{}));

    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(eventsOf<CommunityCardsRevealed>(all).size(), 3U);
    EXPECT_EQ(eventsOf<ShowdownStarted>(all).size(), 1U);
    EXPECT_EQ(engine.publicView().communityCards.size(), 5U);
    EXPECT_EQ(totalChipsAndPot(engine), 2000);
    EXPECT_EQ(engine.publicView().pot, ChipAmount(0));
}

TEST(GameEngineShowdownTest, TheLoserOfAnAllInIsEliminatedAndTheSessionEnds)
{
    int eliminations = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        GameEngine engine = makeEngine(2, GameVariant::TexasHoldem, seed);
        start(engine);
        act(engine, 1, AllIn{});
        const auto events = act(engine, 2, Call{});

        const auto eliminated = eventsOf<PlayerEliminated>(events);
        if (eliminated.empty())
        {
            EXPECT_EQ(chipsOf(engine, 1), 1000) << "a split pot returns both stacks, seed " << seed;
            EXPECT_FALSE(engine.isSessionOver());
            continue;
        }
        ++eliminations;
        ASSERT_EQ(eliminated.size(), 1U);
        const auto view = engine.publicView();
        const auto loser = seatOfPlayer(view, eliminated[0].player);
        EXPECT_EQ(view.players[loser].chips, ChipAmount(0));
        EXPECT_EQ(view.players[loser].seatStatus, SeatStatus::Eliminated);
        EXPECT_EQ(view.players[1 - loser].chips, ChipAmount(2000));
        EXPECT_TRUE(engine.isSessionOver());
        EXPECT_EQ(engine.startHand().error(), EngineError::SessionOver);
    }
    EXPECT_GT(eliminations, 0);
}

TEST(GameEngineShowdownTest, AnEliminatedPlayerIsSkippedByLaterHands)
{
    // Three players; seat 3 is knocked out when the others make it all-in at once.
    for (std::uint64_t seed = 1; seed <= 80; ++seed)
    {
        GameConfig config;
        config.startingChips = ChipAmount(100);
        GameEngine engine = makeEngine(3, GameVariant::TexasHoldem, seed, config);
        start(engine);
        act(engine, 1, AllIn{});
        act(engine, 2, AllIn{});
        act(engine, 3, AllIn{});
        if (engine.phase() != GamePhase::Completed) { continue; }

        const auto view = engine.publicView();
        std::size_t out = 0;
        for (const auto& p : view.players) { out += p.seatStatus == SeatStatus::Eliminated ? 1 : 0; }
        if (out == 0 || engine.isSessionOver()) { continue; }

        ASSERT_TRUE(engine.startHand());
        const auto next = engine.publicView();
        for (const auto& p : next.players)
        {
            EXPECT_EQ(p.cardCount, p.seatStatus == SeatStatus::Eliminated ? 0U : 2U);
        }
        return;   // verified on the first suitable seed
    }
    FAIL() << "no seed produced a single elimination in 80 tries";
}

// ---------------------------------------------------------------- actions

TEST(GameEngineActionTest, ActionsAreRejectedBeforeAHandStarts)
{
    GameEngine engine = makeEngine(3);

    const auto result = engine.processAction({id(1), Fold{}});

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), ActionError::NoActiveRound);
}

TEST(GameEngineActionTest, FoldingMarksThePlayerAndPassesTheTurn)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    ASSERT_EQ(engine.currentPlayer(), id(4));

    const auto events = fold(engine, 4);

    const auto acted = eventsOf<PlayerActed>(events).front();
    EXPECT_EQ(acted.player, id(4));
    EXPECT_TRUE(std::holds_alternative<Fold>(acted.action));
    EXPECT_EQ(acted.committed, ChipAmount(0));
    EXPECT_EQ(eventsOf<PlayerToAct>(events).front().player, id(1));
    EXPECT_EQ(engine.currentPlayer(), id(1));
    EXPECT_EQ(engine.publicView().players[3].handStatus, HandStatus::Folded);
}

TEST(GameEngineActionTest, CallingAndRaisingMoveChipsIntoThePot)
{
    GameEngine engine = makeEngine(3);
    start(engine);   // blinds 5 and 10; player 1 acts

    const auto raised = act(engine, 1, Raise{ChipAmount(30)});
    EXPECT_EQ(eventsOf<PlayerActed>(raised)[0].committed, ChipAmount(30));
    EXPECT_EQ(engine.publicView().pot, ChipAmount(45));
    EXPECT_EQ(engine.publicView().currentBet, ChipAmount(30));
    EXPECT_EQ(engine.currentPlayer(), id(2));

    act(engine, 2, Call{});   // owes 25
    EXPECT_EQ(chipsOf(engine, 2), 970);
    EXPECT_EQ(engine.publicView().pot, ChipAmount(70));
    EXPECT_EQ(totalChipsAndPot(engine), 3000);
}

TEST(GameEngineActionTest, ABettingRoundEndsWhenEveryoneHasAnswered)
{
    GameEngine engine = makeEngine(3);
    start(engine);

    act(engine, 1, Call{});
    act(engine, 2, Call{});
    EXPECT_EQ(engine.phase(), GamePhase::PreFlop);   // the big blind still has the option
    const auto events = act(engine, 3, Check{});

    EXPECT_EQ(engine.phase(), GamePhase::Flop);
    EXPECT_EQ(eventsOf<CommunityCardsRevealed>(events).size(), 1U);
    EXPECT_EQ(engine.publicView().pot, ChipAmount(30));
    EXPECT_EQ(engine.publicView().currentBet, ChipAmount(0));
}

TEST(GameEngineActionTest, ActingOutOfTurnIsRejectedWithoutChangingState)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    const auto potBefore = engine.publicView().pot;

    const auto result = engine.processAction({id(2), Fold{}});

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), ActionError::NotPlayersTurn);
    EXPECT_EQ(engine.currentPlayer(), id(4));
    EXPECT_EQ(engine.publicView().players[1].handStatus, HandStatus::Active);
    EXPECT_EQ(engine.publicView().pot, potBefore);
}

TEST(GameEngineActionTest, UnknownPlayersAreRejected)
{
    GameEngine engine = makeEngine(3);
    start(engine);

    EXPECT_EQ(engine.processAction({id(99), Fold{}}).error(), ActionError::UnknownPlayer);
}

TEST(GameEngineActionTest, AFoldedPlayerCannotActAgain)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    fold(engine, 4);

    const auto result = engine.processAction({id(4), Fold{}});

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), ActionError::PlayerCannotAct);
}

TEST(GameEngineActionTest, IllegalBettingActionsAreRejectedWithoutChangingState)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    const auto before = engine.publicView();

    EXPECT_EQ(engine.processAction({id(1), Check{}}).error(), ActionError::CannotCheck);
    EXPECT_EQ(engine.processAction({id(1), Bet{ChipAmount(50)}}).error(), ActionError::BetNotAllowed);
    EXPECT_EQ(engine.processAction({id(1), Raise{ChipAmount(15)}}).error(), ActionError::BelowMinimum);
    EXPECT_EQ(engine.processAction({id(1), Raise{ChipAmount(5000)}}).error(), ActionError::InsufficientChips);

    const auto after = engine.publicView();
    EXPECT_EQ(after.pot, before.pot);
    EXPECT_EQ(after.currentPlayer, before.currentPlayer);
    EXPECT_EQ(chipsOf(engine, 1), 1000);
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

TEST(GameEngineEarlyEndTest, WhenAllButOneFoldTheHandEndsAndTheLastPlayerIsPaid)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    fold(engine, 1);

    const auto events = fold(engine, 2);   // player 3, the big blind, is the last contender

    ASSERT_EQ(eventsOf<HandEndedWithoutShowdown>(events).size(), 1U);
    EXPECT_EQ(eventsOf<HandEndedWithoutShowdown>(events)[0].winner, id(3));
    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_FALSE(engine.currentPlayer().has_value());
    EXPECT_TRUE(engine.publicView().communityCards.empty());
    EXPECT_EQ(chipsOf(engine, 1), 1000);
    EXPECT_EQ(chipsOf(engine, 2), 995);
    EXPECT_EQ(chipsOf(engine, 3), 1005);
}

TEST(GameEngineEarlyEndTest, TheUnmatchedPartOfTheBlindIsReturnedNotWon)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    fold(engine, 1);

    const auto events = fold(engine, 2);

    const auto returned = eventsOf<UncalledBetReturned>(events);
    ASSERT_EQ(returned.size(), 1U);
    EXPECT_EQ(returned[0].player, id(3));
    EXPECT_EQ(returned[0].amount, ChipAmount(5));
    const auto awards = eventsOf<PotAwarded>(events);
    ASSERT_EQ(awards.size(), 1U);
    EXPECT_EQ(awards[0].amount, ChipAmount(10));
}

TEST(GameEngineEarlyEndTest, TheWinnersCardsAreNotRevealed)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    foldDown(engine);

    for (const auto& player : engine.publicView().players)
    {
        EXPECT_FALSE(player.revealedCards.has_value());
    }
}

TEST(GameEngineEarlyEndTest, NoFurtherActionsAreAcceptedAfterwardsButANewHandCanStart)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    foldDown(engine);

    EXPECT_EQ(engine.processAction({id(3), Fold{}}).error(), ActionError::NoActiveRound);
    EXPECT_TRUE(engine.startHand());
    EXPECT_EQ(engine.handNumber(), 2U);
}

TEST(GameEngineEarlyEndTest, HeadsUpOneFoldEndsTheHand)
{
    GameEngine engine = makeEngine(2);
    start(engine);

    const auto events = fold(engine, 1);

    EXPECT_EQ(eventsOf<HandEndedWithoutShowdown>(events)[0].winner, id(2));
    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(chipsOf(engine, 1), 995);
    EXPECT_EQ(chipsOf(engine, 2), 1005);
}

TEST(GameEngineEarlyEndTest, FoldsAfterTheFlopAlsoEndTheHandEarly)
{
    GameEngine engine = makeEngine(3);
    start(engine);
    playUntil(engine, GamePhase::Flop);   // everyone put in 10
    ASSERT_EQ(engine.currentPlayer(), id(2));
    fold(engine, 2);

    const auto events = fold(engine, 3);

    EXPECT_EQ(eventsOf<HandEndedWithoutShowdown>(events)[0].winner, id(1));
    EXPECT_EQ(engine.phase(), GamePhase::Completed);
    EXPECT_EQ(engine.publicView().communityCards.size(), 3U);
    EXPECT_EQ(chipsOf(engine, 1), 1020);
    EXPECT_EQ(chipsOf(engine, 2), 990);
    EXPECT_EQ(chipsOf(engine, 3), 990);
}

// ---------------------------------------------------------------- privacy and views

TEST(GameEnginePrivacyTest, PublicViewNeverContainsHoleCardsDuringPlay)
{
    GameEngine engine = makeEngine(4);
    start(engine);
    playUntil(engine, GamePhase::Flop);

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
    Events all = start(engine);
    append(all, checkDown(engine));

    for (const GameEvent& event : all)
    {
        if (std::holds_alternative<PrivateCardsDealt>(event.data)) { EXPECT_FALSE(event.isPublic()); }
        else { EXPECT_TRUE(event.isPublic()); }
    }
}

// ---------------------------------------------------------------- invariants

TEST(GameEngineInvariantTest, ChipsAreNeverCreatedOrDestroyedAcrossHands)
{
    GameEngine engine = makeEngine(6);

    for (int hand = 0; hand < 3; ++hand)
    {
        start(engine);
        EXPECT_EQ(totalChipsAndPot(engine), 6000);
        const auto current = engine.currentPlayer();
        act(engine, current->value(), Raise{ChipAmount(40)});
        EXPECT_EQ(totalChipsAndPot(engine), 6000);
        foldDown(engine);
        EXPECT_EQ(totalChipsAndPot(engine), 6000);
        EXPECT_EQ(engine.publicView().pot, ChipAmount(0));
    }
}

TEST(GameEngineInvariantTest, ExactlyOneDealerAndBlindPairAreMarked)
{
    GameEngine engine = makeEngine(7);
    start(engine);

    const auto view = engine.publicView();
    EXPECT_EQ(std::count_if(view.players.begin(), view.players.end(), [](const auto& p) { return p.isDealer; }), 1);
    EXPECT_EQ(std::count_if(view.players.begin(), view.players.end(), [](const auto& p) { return p.isSmallBlind; }), 1);
    EXPECT_EQ(std::count_if(view.players.begin(), view.players.end(), [](const auto& p) { return p.isBigBlind; }), 1);
    EXPECT_EQ(seatOfPlayer(view, *engine.currentPlayer()), 3U);
}
