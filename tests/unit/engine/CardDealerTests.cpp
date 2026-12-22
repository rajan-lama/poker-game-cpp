#include "TestCards.hpp"
#include "poker/common/SeededRandomProvider.hpp"
#include "poker/engine/CardDealer.hpp"
#include "poker/engine/PlayerAction.hpp"
#include "poker/engine/VariantLayout.hpp"

#include <gtest/gtest.h>

#include <set>
#include <string>
#include <vector>

using namespace poker::engine;
using poker::domain::Card;
using poker::domain::Deck;
using poker::domain::Hand;
using poker::testing::card;
using poker::testing::cards;

namespace
{
    Deck stackedDeck(const char* top)
    {
        return Deck::stacked(cards(top)).value();
    }

    std::vector<std::string> names(const Hand& hand)
    {
        std::vector<std::string> out;
        for (const Card& c : hand.getCards()) { out.push_back(c.toString()); }
        return out;
    }
}

TEST(CardDealerTest, DealsOneCardAtATimeAroundTheTable)
{
    Deck deck = stackedDeck("As Kd Qc Jh Ts 9d");
    Hand first(2), second(2), third(2);
    const std::vector<Hand*> hands{&first, &second, &third};

    ASSERT_TRUE(CardDealer::dealPrivateCards(deck, hands, 2));

    EXPECT_EQ(names(first),  (std::vector<std::string>{"As", "Jh"}));
    EXPECT_EQ(names(second), (std::vector<std::string>{"Kd", "Ts"}));
    EXPECT_EQ(names(third),  (std::vector<std::string>{"Qc", "9d"}));
    EXPECT_EQ(deck.remainingCards(), 46U);
}

TEST(CardDealerTest, DealsTheRequestedNumberOfCards)
{
    Deck deck;
    Hand a(5), b(5);
    const std::vector<Hand*> hands{&a, &b};

    ASSERT_TRUE(CardDealer::dealPrivateCards(deck, hands, 5));

    EXPECT_EQ(a.size(), 5U);
    EXPECT_EQ(b.size(), 5U);
}

TEST(CardDealerTest, NoCardIsDealtTwice)
{
    Deck deck;
    poker::common::SeededRandomProvider random(3);
    deck.shuffle(random);
    std::vector<Hand> storage(9, Hand(4));
    std::vector<Hand*> hands;
    for (Hand& h : storage) { hands.push_back(&h); }

    ASSERT_TRUE(CardDealer::dealPrivateCards(deck, hands, 4));

    std::set<std::string> seen;
    for (const Hand& h : storage) { for (const auto& n : names(h)) { seen.insert(n); } }
    EXPECT_EQ(seen.size(), 36U);
    EXPECT_EQ(deck.remainingCards(), 16U);
}

TEST(CardDealerTest, FailsWithoutDealingWhenTheDeckIsTooSmall)
{
    Deck deck = stackedDeck("As Kd");
    for (int i = 0; i < 45; ++i) { (void)deck.drawCard(); }   // 7 cards left
    Hand a(5), b(5);
    const std::vector<Hand*> hands{&a, &b};

    const auto result = CardDealer::dealPrivateCards(deck, hands, 5);   // needs 10

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), DealError::DeckExhausted);
    EXPECT_EQ(deck.remainingCards(), 7U);
    EXPECT_TRUE(a.empty());
    EXPECT_TRUE(b.empty());
}

TEST(CardDealerTest, FailsWithoutDealingWhenAHandCannotHoldTheCards)
{
    Deck deck;
    Hand roomy(5), tight(1);
    const std::vector<Hand*> hands{&roomy, &tight};

    const auto result = CardDealer::dealPrivateCards(deck, hands, 2);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), DealError::HandFull);
    EXPECT_EQ(deck.remainingCards(), 52U);
    EXPECT_TRUE(roomy.empty());
}

TEST(CardDealerTest, NullHandIsRejected)
{
    Deck deck;
    Hand a(2);
    const std::vector<Hand*> hands{&a, nullptr};

    const auto result = CardDealer::dealPrivateCards(deck, hands, 2);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), DealError::InvalidArgument);
    EXPECT_EQ(deck.remainingCards(), 52U);
}

TEST(CardDealerTest, DealingToNoOneChangesNothing)
{
    Deck deck;

    EXPECT_TRUE(CardDealer::dealPrivateCards(deck, {}, 2));
    EXPECT_EQ(deck.remainingCards(), 52U);
}

TEST(CardDealerTest, CommunityDealBurnsOneCardFirst)
{
    Deck deck = stackedDeck("2c 9s Ah Kd Qc");
    Hand board(5);

    ASSERT_TRUE(CardDealer::dealCommunityCards(deck, board, 3));

    EXPECT_EQ(names(board), (std::vector<std::string>{"9s", "Ah", "Kd"}));   // 2c was burned
    EXPECT_EQ(deck.remainingCards(), 48U);
    EXPECT_FALSE(board.contains(card("2c")));
}

TEST(CardDealerTest, FlopTurnAndRiverUseThreeSeparateBurns)
{
    Deck deck;
    Hand board(5);

    ASSERT_TRUE(CardDealer::dealCommunityCards(deck, board, 3));
    ASSERT_TRUE(CardDealer::dealCommunityCards(deck, board, 1));
    ASSERT_TRUE(CardDealer::dealCommunityCards(deck, board, 1));

    EXPECT_EQ(board.size(), 5U);
    EXPECT_EQ(deck.remainingCards(), 52U - 5U - 3U);
}

TEST(CardDealerTest, CommunityDealFailsWithoutChangesWhenTheBoardWouldOverflow)
{
    Deck deck;
    Hand board(5);
    ASSERT_TRUE(CardDealer::dealCommunityCards(deck, board, 5));
    const std::size_t remaining = deck.remainingCards();

    const auto result = CardDealer::dealCommunityCards(deck, board, 1);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), DealError::HandFull);
    EXPECT_EQ(deck.remainingCards(), remaining);
    EXPECT_EQ(board.size(), 5U);
}

TEST(CardDealerTest, CommunityDealFailsWhenTheBurnPlusCardsExceedTheDeck)
{
    Deck deck;
    for (int i = 0; i < 50; ++i) { (void)deck.drawCard(); }   // 2 cards left
    Hand board(5);

    const auto result = CardDealer::dealCommunityCards(deck, board, 2);   // burn + 2 = 3

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), DealError::DeckExhausted);
    EXPECT_EQ(deck.remainingCards(), 2U);
    EXPECT_TRUE(board.empty());
}

TEST(VariantLayoutTest, DescribesWhatEachVariantDeals)
{
    using poker::domain::GameVariant;
    const auto holdem = VariantLayout::forVariant(GameVariant::TexasHoldem);
    const auto omaha = VariantLayout::forVariant(GameVariant::Omaha);
    const auto draw = VariantLayout::forVariant(GameVariant::FiveCardDraw);

    EXPECT_EQ(holdem.privateCards, 2U);
    EXPECT_EQ(holdem.communityTotal(), 5U);
    EXPECT_EQ(omaha.privateCards, 4U);
    EXPECT_EQ(omaha.communityTotal(), 5U);
    EXPECT_EQ(draw.privateCards, 5U);
    EXPECT_EQ(draw.communityTotal(), 0U);
}

TEST(PlayerActionTest, ActionsAreValuesCarryingTheirPlayerAndKind)
{
    using namespace poker::domain;
    const PlayerAction fold{PlayerId(7), Fold{}};
    const PlayerAction raise{PlayerId(8), Raise{ChipAmount(120)}};

    EXPECT_EQ(fold.playerId, PlayerId(7));
    EXPECT_TRUE(std::holds_alternative<Fold>(fold.action));
    EXPECT_EQ(raise.playerId, PlayerId(8));
    ASSERT_TRUE(std::holds_alternative<Raise>(raise.action));
    EXPECT_EQ(std::get<Raise>(raise.action).raiseTo, ChipAmount(120));
}
