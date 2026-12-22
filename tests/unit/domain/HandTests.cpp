#include "poker/domain/Hand.hpp"

#include <gtest/gtest.h>

using poker::domain::Card;
using poker::domain::Hand;
using poker::domain::HandError;
using poker::domain::Rank;
using poker::domain::Suit;

namespace
{
    const Card ACE_SPADES(Suit::Spades, Rank::Ace);
    const Card KING_HEARTS(Suit::Hearts, Rank::King);
    const Card TWO_CLUBS(Suit::Clubs, Rank::Two);
}

TEST(HandTest, NewHandIsEmpty)
{
    const Hand hand;

    EXPECT_TRUE(hand.empty());
    EXPECT_EQ(hand.size(), 0U);
}

TEST(HandTest, AddsAndExposesCardsInOrder)
{
    Hand hand;

    ASSERT_TRUE(hand.addCard(ACE_SPADES));
    ASSERT_TRUE(hand.addCard(KING_HEARTS));

    ASSERT_EQ(hand.size(), 2U);
    EXPECT_EQ(hand.getCards()[0], ACE_SPADES);
    EXPECT_EQ(hand.getCards()[1], KING_HEARTS);
    EXPECT_TRUE(hand.contains(ACE_SPADES));
    EXPECT_FALSE(hand.contains(TWO_CLUBS));
}

TEST(HandTest, RejectsDuplicateCardAndStaysUnchanged)
{
    Hand hand;
    ASSERT_TRUE(hand.addCard(ACE_SPADES));

    const auto result = hand.addCard(ACE_SPADES);

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), HandError::DuplicateCard);
    EXPECT_EQ(hand.size(), 1U);
}

TEST(HandTest, RejectsCardsBeyondCapacityAndStaysUnchanged)
{
    Hand hand(2);
    ASSERT_TRUE(hand.addCard(ACE_SPADES));
    ASSERT_TRUE(hand.addCard(KING_HEARTS));

    const auto result = hand.addCard(TWO_CLUBS);

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), HandError::HandFull);
    EXPECT_EQ(hand.size(), 2U);
    EXPECT_FALSE(hand.contains(TWO_CLUBS));
}

TEST(HandTest, ReportsItsCapacity)
{
    EXPECT_EQ(Hand(5).capacity(), 5U);
    EXPECT_EQ(Hand().capacity(), Hand::UNLIMITED);
}

TEST(HandTest, RemovesACard)
{
    Hand hand;
    ASSERT_TRUE(hand.addCard(ACE_SPADES));
    ASSERT_TRUE(hand.addCard(KING_HEARTS));

    ASSERT_TRUE(hand.removeCard(ACE_SPADES));

    EXPECT_EQ(hand.size(), 1U);
    EXPECT_FALSE(hand.contains(ACE_SPADES));
    EXPECT_TRUE(hand.contains(KING_HEARTS));
}

TEST(HandTest, RemovingAbsentCardFailsAndStaysUnchanged)
{
    Hand hand;
    ASSERT_TRUE(hand.addCard(ACE_SPADES));

    const auto result = hand.removeCard(TWO_CLUBS);

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), HandError::CardNotFound);
    EXPECT_EQ(hand.size(), 1U);
}

TEST(HandTest, RemovingFreesCapacity)
{
    Hand hand(1);
    ASSERT_TRUE(hand.addCard(ACE_SPADES));
    ASSERT_TRUE(hand.removeCard(ACE_SPADES));

    EXPECT_TRUE(hand.addCard(KING_HEARTS));
}

TEST(HandTest, ClearEmptiesTheHandButKeepsCapacity)
{
    Hand hand(3);
    ASSERT_TRUE(hand.addCard(ACE_SPADES));

    hand.clear();

    EXPECT_TRUE(hand.empty());
    EXPECT_EQ(hand.capacity(), 3U);
}
