#include "poker/domain/Card.hpp"

#include <gtest/gtest.h>

#include <set>
#include <stdexcept>
#include <utility>

using poker::domain::ALL_RANKS;
using poker::domain::ALL_SUITS;
using poker::domain::Card;
using poker::domain::Rank;
using poker::domain::Suit;

TEST(CardTest, ExposesSuitAndRank)
{
    const Card card(Suit::Spades, Rank::Ace);

    EXPECT_EQ(card.getSuit(), Suit::Spades);
    EXPECT_EQ(card.getRank(), Rank::Ace);
}

TEST(CardTest, EqualCardsCompareEqual)
{
    const Card first(Suit::Hearts, Rank::Ten);
    const Card second(Suit::Hearts, Rank::Ten);

    EXPECT_TRUE(first == second);
    EXPECT_TRUE(first.equals(second));
}

TEST(CardTest, DifferentSuitCompareUnequal)
{
    EXPECT_FALSE(Card(Suit::Hearts, Rank::Ten) == Card(Suit::Clubs, Rank::Ten));
}

TEST(CardTest, DifferentRankCompareUnequal)
{
    EXPECT_FALSE(Card(Suit::Hearts, Rank::Ten) == Card(Suit::Hearts, Rank::Nine));
}

TEST(CardTest, RejectsInvalidSuit)
{
    EXPECT_THROW(Card(static_cast<Suit>(9), Rank::Ace), std::invalid_argument);
}

TEST(CardTest, RejectsInvalidRank)
{
    EXPECT_THROW(Card(Suit::Hearts, static_cast<Rank>(1)), std::invalid_argument);
    EXPECT_THROW(Card(Suit::Hearts, static_cast<Rank>(15)), std::invalid_argument);
}

TEST(CardTest, ToStringIsReadable)
{
    EXPECT_EQ(Card(Suit::Spades, Rank::Ace).toString(), "As");
    EXPECT_EQ(Card(Suit::Diamonds, Rank::Ten).toString(), "Td");
    EXPECT_EQ(Card(Suit::Hearts, Rank::Two).toString(), "2h");
    EXPECT_EQ(Card(Suit::Clubs, Rank::King).toString(), "Kc");
}

TEST(CardTest, AllSuitAndRankCombinationsAreValidAndDistinct)
{
    std::set<std::string> seen;
    for (const Suit suit : ALL_SUITS)
    {
        for (const Rank rank : ALL_RANKS)
        {
            seen.insert(Card(suit, rank).toString());
        }
    }

    EXPECT_EQ(seen.size(), 52U);
}

TEST(CardTest, RanksAreOrderedTwoThroughAce)
{
    EXPECT_LT(static_cast<int>(Rank::Two), static_cast<int>(Rank::Three));
    EXPECT_LT(static_cast<int>(Rank::King), static_cast<int>(Rank::Ace));
    EXPECT_EQ(ALL_RANKS.size(), 13U);
    EXPECT_EQ(ALL_SUITS.size(), 4U);
}
