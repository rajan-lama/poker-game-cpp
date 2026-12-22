#include <algorithm>
#include "poker/common/SeededRandomProvider.hpp"
#include "poker/domain/Deck.hpp"

#include <gtest/gtest.h>

#include <map>
#include <set>
#include <string>
#include <vector>

using poker::common::SeededRandomProvider;
using poker::domain::ALL_RANKS;
using poker::domain::ALL_SUITS;
using poker::domain::Card;
using poker::domain::Deck;
using poker::domain::DeckError;
using poker::domain::Rank;
using poker::domain::Suit;

namespace
{
    std::vector<Card> drawAll(Deck& deck)
    {
        std::vector<Card> cards;
        while (auto result = deck.drawCard())
        {
            cards.push_back(result.value());
        }
        return cards;
    }

    std::vector<std::string> names(const std::vector<Card>& cards)
    {
        std::vector<std::string> out;
        for (const Card& card : cards)
        {
            out.push_back(card.toString());
        }
        return out;
    }
}

TEST(DeckTest, NewDeckHasFiftyTwoCards)
{
    const Deck deck;

    EXPECT_EQ(deck.remainingCards(), 52U);
}

TEST(DeckTest, NewDeckContainsFiftyTwoUniqueCards)
{
    Deck deck;

    const auto names52 = names(drawAll(deck));

    EXPECT_EQ(names52.size(), 52U);
    EXPECT_EQ(std::set<std::string>(names52.begin(), names52.end()).size(), 52U);
}

TEST(DeckTest, EverySuitHasThirteenCardsAndEveryRankFour)
{
    Deck deck;
    std::map<Suit, int> perSuit;
    std::map<Rank, int> perRank;

    for (const Card& card : drawAll(deck))
    {
        ++perSuit[card.getSuit()];
        ++perRank[card.getRank()];
    }

    for (const Suit suit : ALL_SUITS)
    {
        EXPECT_EQ(perSuit[suit], 13);
    }
    for (const Rank rank : ALL_RANKS)
    {
        EXPECT_EQ(perRank[rank], 4);
    }
}

TEST(DeckTest, DrawingReducesRemainingCards)
{
    Deck deck;

    ASSERT_TRUE(deck.drawCard().hasValue());
    ASSERT_TRUE(deck.drawCard().hasValue());

    EXPECT_EQ(deck.remainingCards(), 50U);
}

TEST(DeckTest, DrawingFromEmptyDeckFailsWithoutChangingState)
{
    Deck deck;
    (void)drawAll(deck);

    const auto result = deck.drawCard();

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), DeckError::Empty);
    EXPECT_EQ(deck.remainingCards(), 0U);
}

TEST(DeckTest, ResetRestoresACompleteDeck)
{
    Deck deck;
    (void)drawAll(deck);

    deck.reset();

    EXPECT_EQ(deck.remainingCards(), 52U);
    EXPECT_EQ(drawAll(deck).size(), 52U);
}

TEST(DeckTest, ShufflePreservesAllFiftyTwoUniqueCards)
{
    Deck deck;
    SeededRandomProvider random(1234);

    deck.shuffle(random);
    const auto shuffled = names(drawAll(deck));

    EXPECT_EQ(shuffled.size(), 52U);
    EXPECT_EQ(std::set<std::string>(shuffled.begin(), shuffled.end()).size(), 52U);
}

TEST(DeckTest, ShuffleChangesTheOrder)
{
    Deck ordered;
    Deck shuffled;
    SeededRandomProvider random(1234);
    shuffled.shuffle(random);

    EXPECT_NE(names(drawAll(ordered)), names(drawAll(shuffled)));
}

TEST(DeckTest, SameSeedGivesSameDeal)
{
    Deck first;
    Deck second;
    SeededRandomProvider randomOne(99);
    SeededRandomProvider randomTwo(99);

    first.shuffle(randomOne);
    second.shuffle(randomTwo);

    EXPECT_EQ(names(drawAll(first)), names(drawAll(second)));
}

TEST(DeckTest, DifferentSeedsGiveDifferentDeals)
{
    Deck first;
    Deck second;
    SeededRandomProvider randomOne(1);
    SeededRandomProvider randomTwo(2);

    first.shuffle(randomOne);
    second.shuffle(randomTwo);

    EXPECT_NE(names(drawAll(first)), names(drawAll(second)));
}

TEST(DeckTest, ShuffleDoesNotTouchCardsAlreadyDrawn)
{
    Deck deck;
    SeededRandomProvider random(5);
    const std::vector<Card> dealt{deck.drawCard().value(), deck.drawCard().value(), deck.drawCard().value()};

    deck.shuffle(random);
    const auto rest = drawAll(deck);

    EXPECT_EQ(rest.size(), 49U);
    for (const Card& card : dealt)
    {
        EXPECT_EQ(std::count(rest.begin(), rest.end(), card), 0) << card.toString() << " reappeared";
    }
}

TEST(DeckTest, StackedDeckDealsTheRequestedCardsFirst)
{
    const std::vector<Card> top{Card(Suit::Spades, Rank::Ace), Card(Suit::Hearts, Rank::King), Card(Suit::Clubs, Rank::Two)};

    auto result = Deck::stacked(top);
    ASSERT_TRUE(result.hasValue());
    Deck deck = std::move(result).value();

    EXPECT_EQ(deck.drawCard().value(), top[0]);
    EXPECT_EQ(deck.drawCard().value(), top[1]);
    EXPECT_EQ(deck.drawCard().value(), top[2]);
}

TEST(DeckTest, StackedDeckStillHoldsFiftyTwoUniqueCards)
{
    auto result = Deck::stacked({Card(Suit::Spades, Rank::Ace), Card(Suit::Hearts, Rank::King)});
    ASSERT_TRUE(result.hasValue());
    Deck deck = std::move(result).value();

    const auto all = names(drawAll(deck));

    EXPECT_EQ(all.size(), 52U);
    EXPECT_EQ(std::set<std::string>(all.begin(), all.end()).size(), 52U);
}

TEST(DeckTest, StackedDeckRejectsDuplicateCards)
{
    const auto result = Deck::stacked({Card(Suit::Spades, Rank::Ace), Card(Suit::Spades, Rank::Ace)});

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), DeckError::DuplicateCard);
}

TEST(DeckTest, EmptyStackIsAStandardDeck)
{
    auto result = Deck::stacked({});
    ASSERT_TRUE(result.hasValue());

    EXPECT_EQ(result.value().remainingCards(), 52U);
}

TEST(DeckTest, FullyStackedDeckCanBeBuilt)
{
    Deck source;
    std::vector<Card> all = drawAll(source);
    std::reverse(all.begin(), all.end());

    auto result = Deck::stacked(all);
    ASSERT_TRUE(result.hasValue());
    Deck deck = std::move(result).value();

    EXPECT_EQ(drawAll(deck), all);
}

// Regression guard for reproducibility (DECISIONS.md D-14). The expected deal was
// recorded from this implementation; it fails if the shuffle algorithm or the
// seeded provider changes, which would silently break recorded seeds. It is not
// an independent proof of correctness (see the statistical tests above).
TEST(DeckTest, ShuffleWithRecordedSeedGivesRecordedDeal)
{
    Deck deck;
    SeededRandomProvider random(12345);

    deck.shuffle(random);
    std::vector<Card> firstEight;
    for (int i = 0; i < 8; ++i)
    {
        firstEight.push_back(deck.drawCard().value());
    }

    const std::vector<std::string> expected{"7d", "Qh", "Ad", "6c", "Qs", "5h", "4s", "Ac"};
    EXPECT_EQ(names(firstEight), expected);
}

// ---------------------------------------------------------------- returnToStock

namespace
{
    std::vector<Card> drawCards(Deck& deck, std::size_t count)
    {
        std::vector<Card> out;
        for (std::size_t i = 0; i < count; ++i) { out.push_back(deck.drawCard().value()); }
        return out;
    }
}

TEST(DeckReturnToStockTest, ReturnedCardsAreDrawnAgainAfterTheCardsAlreadyWaiting)
{
    Deck deck;
    const auto dealt = drawCards(deck, 10);
    SeededRandomProvider random(5);

    ASSERT_TRUE(deck.returnToStock(std::span<const Card>(dealt.data(), 3), random));

    EXPECT_EQ(deck.remainingCards(), 42U + 3U);
    // The 42 untouched cards still come first, in their original order.
    Deck reference;
    drawCards(reference, 10);
    for (int i = 0; i < 42; ++i) { EXPECT_EQ(deck.drawCard().value(), reference.drawCard().value()); }
    std::set<std::string> returned;
    for (const Card& card : drawCards(deck, 3)) { returned.insert(card.toString()); }
    EXPECT_EQ(returned, (std::set<std::string>{dealt[0].toString(), dealt[1].toString(), dealt[2].toString()}));
}

TEST(DeckReturnToStockTest, TheReturnedCardsAreShuffledWithTheProvider)
{
    std::set<std::string> orders;
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        Deck deck;
        const auto dealt = drawCards(deck, 52);
        SeededRandomProvider random(seed);
        ASSERT_TRUE(deck.returnToStock(dealt, random));
        std::string order;
        for (const Card& card : drawCards(deck, 5)) { order += card.toString(); }
        orders.insert(order);
    }
    EXPECT_GT(orders.size(), 10U);
}

TEST(DeckReturnToStockTest, EveryCardStaysUniqueAndAccountedFor)
{
    Deck deck;
    SeededRandomProvider random(9);
    deck.shuffle(random);
    const auto dealt = drawCards(deck, 30);
    ASSERT_TRUE(deck.returnToStock(std::span<const Card>(dealt.data() + 5, 20), random));

    std::set<std::string> seen;
    std::size_t total = 0;
    while (auto card = deck.drawCard()) { seen.insert(card.value().toString()); ++total; }

    EXPECT_EQ(total, 22U + 20U);   // 22 never dealt, 20 returned; the other 10 stay with their holders
    EXPECT_EQ(seen.size(), total);
    for (std::size_t i = 0; i < 5; ++i) { EXPECT_EQ(seen.count(dealt[i].toString()), 0U); }
}

TEST(DeckReturnToStockTest, ARejectedReturnChangesNothing)
{
    Deck deck;
    const auto dealt = drawCards(deck, 5);
    Deck reference;
    const Card stillInStock = drawCards(reference, 6).back();   // the sixth card of the unshuffled deck
    SeededRandomProvider random(1);

    EXPECT_EQ(deck.returnToStock(std::vector<Card>{dealt[0], dealt[0]}, random).error(), DeckError::DuplicateCard);
    EXPECT_EQ(deck.returnToStock(std::vector<Card>{stillInStock}, random).error(), DeckError::NotDealt);
    // One valid card next to an invalid one must not be returned either.
    EXPECT_EQ(deck.returnToStock(std::vector<Card>{dealt[1], stillInStock}, random).error(), DeckError::NotDealt);

    EXPECT_EQ(deck.remainingCards(), 47U);
    EXPECT_EQ(deck.drawCard().value(), stillInStock);
}

TEST(DeckReturnToStockTest, ReturningNothingIsAllowed)
{
    Deck deck;
    drawCards(deck, 3);
    SeededRandomProvider random(1);

    EXPECT_TRUE(deck.returnToStock({}, random));
    EXPECT_EQ(deck.remainingCards(), 49U);
}
