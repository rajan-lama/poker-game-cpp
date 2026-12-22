#include <limits>
#include "PlayerTestAccess.hpp"
#include "poker/domain/Player.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <unordered_set>

using namespace poker::domain;

namespace
{
    Player makePlayer(std::int64_t chips = 100)
    {
        return Player(PlayerId(1), "Alice", PlayerType::Human, ChipAmount(chips));
    }

    const Card ACE_SPADES(Suit::Spades, Rank::Ace);
}

TEST(PlayerIdTest, ComparesAndHashes)
{
    EXPECT_EQ(PlayerId(3), PlayerId(3));
    EXPECT_NE(PlayerId(3), PlayerId(4));
    EXPECT_LT(PlayerId(3), PlayerId(4));

    std::unordered_set<PlayerId> ids{PlayerId(1), PlayerId(2), PlayerId(1)};
    EXPECT_EQ(ids.size(), 2U);
}

TEST(PlayerTest, StartsSeatedAndActiveWithItsStack)
{
    const Player player = makePlayer(250);

    EXPECT_EQ(player.getId(), PlayerId(1));
    EXPECT_EQ(player.getName(), "Alice");
    EXPECT_EQ(player.getType(), PlayerType::Human);
    EXPECT_EQ(player.getChipBalance(), ChipAmount(250));
    EXPECT_TRUE(player.getHand().empty());
    EXPECT_EQ(player.getHandStatus(), HandStatus::Active);
    EXPECT_EQ(player.getSeatStatus(), SeatStatus::Seated);
    EXPECT_TRUE(player.isActive());
    EXPECT_FALSE(player.isAllIn());
    EXPECT_FALSE(player.isFolded());
}

TEST(PlayerTest, EmptyNameIsRejected)
{
    EXPECT_THROW(Player(PlayerId(1), "", PlayerType::Human, ChipAmount(1)), std::invalid_argument);
}

TEST(PlayerTest, DebitReducesBalance)
{
    Player player = makePlayer(100);

    ASSERT_TRUE(PlayerTestAccess::debit(player, ChipAmount(30)));

    EXPECT_EQ(player.getChipBalance(), ChipAmount(70));
}

TEST(PlayerTest, DebitCanTakeTheWholeStack)
{
    Player player = makePlayer(100);

    ASSERT_TRUE(PlayerTestAccess::debit(player, ChipAmount(100)));

    EXPECT_TRUE(player.getChipBalance().isZero());
}

TEST(PlayerTest, DebitBeyondBalanceFailsAndStaysUnchanged)
{
    Player player = makePlayer(100);

    const auto result = PlayerTestAccess::debit(player, ChipAmount(101));

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), PlayerError::InsufficientChips);
    EXPECT_EQ(player.getChipBalance(), ChipAmount(100));
}

TEST(PlayerTest, FoldedPlayerCannotCommitChips)
{
    Player player = makePlayer(100);
    ASSERT_TRUE(PlayerTestAccess::setHand(player, HandStatus::Folded));

    const auto result = PlayerTestAccess::debit(player, ChipAmount(10));

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), PlayerError::NotActive);
    EXPECT_EQ(player.getChipBalance(), ChipAmount(100));
}

TEST(PlayerTest, AllInPlayerCannotCommitMoreChips)
{
    Player player = makePlayer(100);
    ASSERT_TRUE(PlayerTestAccess::debit(player, ChipAmount(100)));
    ASSERT_TRUE(PlayerTestAccess::setHand(player, HandStatus::AllIn));

    const auto result = PlayerTestAccess::debit(player, ChipAmount(1));

    ASSERT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), PlayerError::NotActive);
}

TEST(PlayerTest, SittingOutPlayerCannotCommitChips)
{
    Player player = makePlayer(100);
    ASSERT_TRUE(PlayerTestAccess::setSeat(player, SeatStatus::SittingOut));

    EXPECT_EQ(PlayerTestAccess::debit(player, ChipAmount(1)).error(), PlayerError::NotActive);
    EXPECT_FALSE(player.isActive());
}

TEST(PlayerTest, CreditAddsChips)
{
    Player player = makePlayer(100);

    PlayerTestAccess::credit(player, ChipAmount(50));

    EXPECT_EQ(player.getChipBalance(), ChipAmount(150));
}

TEST(PlayerTest, CreditOverflowIsAnImpossibleStateAndLeavesBalanceUnchanged)
{
    Player player = makePlayer(std::numeric_limits<std::int64_t>::max());

    EXPECT_THROW(PlayerTestAccess::credit(player, ChipAmount(1)), std::overflow_error);
    EXPECT_EQ(player.getChipBalance().value(), std::numeric_limits<std::int64_t>::max());
}

TEST(PlayerTest, FoldedAndAllInStatusesAreReported)
{
    Player folded = makePlayer();
    Player allIn = makePlayer();

    ASSERT_TRUE(PlayerTestAccess::setHand(folded, HandStatus::Folded));
    ASSERT_TRUE(PlayerTestAccess::setHand(allIn, HandStatus::AllIn));

    EXPECT_TRUE(folded.isFolded());
    EXPECT_FALSE(folded.isActive());
    EXPECT_TRUE(allIn.isAllIn());
    EXPECT_FALSE(allIn.isActive());
}

TEST(PlayerTest, HandStatusCannotLeaveFoldedOrAllInWithinAHand)
{
    Player player = makePlayer();
    ASSERT_TRUE(PlayerTestAccess::setHand(player, HandStatus::Folded));

    for (const HandStatus status : {HandStatus::Active, HandStatus::AllIn, HandStatus::Folded})
    {
        const auto result = PlayerTestAccess::setHand(player, status);
        ASSERT_FALSE(result.hasValue());
        EXPECT_EQ(result.error(), PlayerError::InvalidStatusTransition);
    }
    EXPECT_EQ(player.getHandStatus(), HandStatus::Folded);
}

TEST(PlayerTest, ActiveToActiveIsNotATransition)
{
    Player player = makePlayer();

    EXPECT_EQ(PlayerTestAccess::setHand(player, HandStatus::Active).error(), PlayerError::InvalidStatusTransition);
}

TEST(PlayerTest, SeatStatusTransitions)
{
    Player player = makePlayer();

    ASSERT_TRUE(PlayerTestAccess::setSeat(player, SeatStatus::SittingOut));
    ASSERT_TRUE(PlayerTestAccess::setSeat(player, SeatStatus::Seated));
    ASSERT_TRUE(PlayerTestAccess::setSeat(player, SeatStatus::Eliminated));
    EXPECT_EQ(player.getSeatStatus(), SeatStatus::Eliminated);
}

TEST(PlayerTest, EliminationIsFinal)
{
    Player player = makePlayer();
    ASSERT_TRUE(PlayerTestAccess::setSeat(player, SeatStatus::Eliminated));

    for (const SeatStatus status : {SeatStatus::Seated, SeatStatus::SittingOut, SeatStatus::Eliminated})
    {
        EXPECT_EQ(PlayerTestAccess::setSeat(player, status).error(), PlayerError::InvalidStatusTransition);
    }
    EXPECT_EQ(player.getSeatStatus(), SeatStatus::Eliminated);
}

TEST(PlayerTest, ResetForNewHandClearsCardsAndStatusButKeepsChips)
{
    Player player = makePlayer(100);
    ASSERT_TRUE(PlayerTestAccess::hand(player).addCard(ACE_SPADES));
    ASSERT_TRUE(PlayerTestAccess::debit(player, ChipAmount(40)));
    ASSERT_TRUE(PlayerTestAccess::setHand(player, HandStatus::Folded));

    PlayerTestAccess::reset(player);

    EXPECT_TRUE(player.getHand().empty());
    EXPECT_EQ(player.getHandStatus(), HandStatus::Active);
    EXPECT_EQ(player.getChipBalance(), ChipAmount(60));
    EXPECT_EQ(player.getSeatStatus(), SeatStatus::Seated);
}

TEST(PlayerTest, PrivateCardsAreHeldInThePlayersHand)
{
    Player player = makePlayer();

    ASSERT_TRUE(PlayerTestAccess::hand(player).addCard(ACE_SPADES));

    EXPECT_TRUE(player.getHand().contains(ACE_SPADES));
}
