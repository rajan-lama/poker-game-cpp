#include "poker/common/SeededRandomProvider.hpp"
#include "poker/engine/PotManager.hpp"
#include "poker/evaluation/HandEvaluator.hpp"

#include "TestCards.hpp"

#include <gtest/gtest.h>

#include <numeric>

using namespace poker::engine;
using poker::domain::ChipAmount;
using poker::domain::Player;
using poker::domain::PlayerId;
using poker::domain::PlayerType;
using poker::evaluation::HandEvaluationResult;
using poker::evaluation::HandEvaluator;
using poker::testing::cards;

namespace
{
    ChipAmount C(std::int64_t v) { return ChipAmount(v); }

    std::vector<ChipAmount> chips(std::vector<std::int64_t> values)
    {
        std::vector<ChipAmount> out;
        for (const auto v : values) { out.push_back(C(v)); }
        return out;
    }

    PotBreakdown calc(std::vector<std::int64_t> contributions, std::vector<int> folded = {})
    {
        folded.resize(contributions.size(), 0);
        std::vector<bool> f(folded.begin(), folded.end());
        std::vector<char> flags(f.begin(), f.end());
        std::unique_ptr<bool[]> raw(new bool[flags.size()]);
        for (std::size_t i = 0; i < flags.size(); ++i) { raw[i] = flags[i] != 0; }
        const auto c = chips(contributions);
        auto result = PotManager::calculate(c, std::span<const bool>(raw.get(), flags.size()));
        EXPECT_TRUE(result);
        return result ? std::move(result).value() : PotBreakdown{};
    }

    HandEvaluationResult hand(const char* text) { return HandEvaluator::bestOf(cards(text)).value(); }

    using Hands = std::vector<std::optional<HandEvaluationResult>>;

    std::int64_t potTotal(const PotBreakdown& b)
    {
        std::int64_t total = b.uncalled ? b.uncalled->amount.value() : 0;
        for (const auto& pot : b.pots) { total += pot.amount.value(); }
        return total;
    }

    // Hands in strength order: strong > medium > weak. Two "medium" hands tie.
    const char* STRONG = "As Ad Ah Kc Kd";    // full house
    const char* MEDIUM_A = "9h 8d 7c 6s 5h";  // straight
    const char* MEDIUM_B = "9d 8c 7s 6h 5d";  // the same straight
    const char* WEAK = "2c 5d 7h 9s Jd";      // high card
}

// ---------------------------------------------------------------- calculate

TEST(PotCalculateTest, EqualContributionsFormOneMainPot)
{
    const auto b = calc({100, 100, 100});

    ASSERT_EQ(b.pots.size(), 1U);
    EXPECT_EQ(b.pots[0].amount, C(300));
    EXPECT_EQ(b.pots[0].eligibleSeats, (std::vector<std::size_t>{0, 1, 2}));
    EXPECT_FALSE(b.uncalled.has_value());
}

TEST(PotCalculateTest, TheRulebookExampleReturnsTheUncalledExcessAndMakesOneSidePot)
{
    // GAME_RULES.md §8.4: contributions 100 / 200 / 300.
    const auto b = calc({100, 200, 300});

    ASSERT_EQ(b.pots.size(), 2U);
    EXPECT_EQ(b.pots[0].amount, C(300));
    EXPECT_EQ(b.pots[0].eligibleSeats, (std::vector<std::size_t>{0, 1, 2}));
    EXPECT_EQ(b.pots[1].amount, C(200));
    EXPECT_EQ(b.pots[1].eligibleSeats, (std::vector<std::size_t>{1, 2}));
    ASSERT_TRUE(b.uncalled.has_value());
    EXPECT_EQ(b.uncalled->seat, 2U);
    EXPECT_EQ(b.uncalled->amount, C(100));
}

TEST(PotCalculateTest, ASeriesOfAllInsBuildsSeveralSidePots)
{
    const auto b = calc({50, 120, 200, 200});

    ASSERT_EQ(b.pots.size(), 3U);
    EXPECT_EQ(b.pots[0].amount, C(200));   // 50 x 4
    EXPECT_EQ(b.pots[1].amount, C(210));   // 70 x 3
    EXPECT_EQ(b.pots[1].eligibleSeats, (std::vector<std::size_t>{1, 2, 3}));
    EXPECT_EQ(b.pots[2].amount, C(160));   // 80 x 2
    EXPECT_EQ(b.pots[2].eligibleSeats, (std::vector<std::size_t>{2, 3}));
    EXPECT_FALSE(b.uncalled.has_value());
}

TEST(PotCalculateTest, FoldedChipsStayInThePotButTheFolderCannotWin)
{
    const auto b = calc({30, 100, 100, 100}, {1, 0, 0, 0});

    ASSERT_EQ(b.pots.size(), 1U);
    EXPECT_EQ(b.pots[0].amount, C(330));
    EXPECT_EQ(b.pots[0].eligibleSeats, (std::vector<std::size_t>{1, 2, 3}));
}

TEST(PotCalculateTest, FoldedChipsBelowALevelJoinTheLowerPots)
{
    // Seat 3 folded after putting in 30; seat 0 is all-in for 50.
    const auto b = calc({50, 100, 100, 30}, {0, 0, 0, 1});

    ASSERT_EQ(b.pots.size(), 2U);
    EXPECT_EQ(b.pots[0].amount, C(180));   // 50 x 3 + 30
    EXPECT_EQ(b.pots[0].eligibleSeats, (std::vector<std::size_t>{0, 1, 2}));
    EXPECT_EQ(b.pots[1].amount, C(100));
    EXPECT_EQ(b.pots[1].eligibleSeats, (std::vector<std::size_t>{1, 2}));
}

TEST(PotCalculateTest, HeadsUpAnUnmatchedBetIsReturned)
{
    const auto b = calc({100, 60});

    ASSERT_EQ(b.pots.size(), 1U);
    EXPECT_EQ(b.pots[0].amount, C(120));
    ASSERT_TRUE(b.uncalled.has_value());
    EXPECT_EQ(b.uncalled->seat, 0U);
    EXPECT_EQ(b.uncalled->amount, C(40));
}

TEST(PotCalculateTest, ATiedTopContributionHasNoUncalledBet)
{
    const auto b = calc({100, 100, 40});

    EXPECT_FALSE(b.uncalled.has_value());
    ASSERT_EQ(b.pots.size(), 2U);
    EXPECT_EQ(b.pots[0].amount, C(120));
    EXPECT_EQ(b.pots[1].amount, C(120));
}

TEST(PotCalculateTest, EveryoneElseFoldingLeavesTheWinnerAllTheChips)
{
    const auto b = calc({10, 20, 20, 5}, {1, 1, 0, 1});

    ASSERT_EQ(b.pots.size(), 1U);
    EXPECT_EQ(b.pots[0].eligibleSeats, (std::vector<std::size_t>{2}));
    EXPECT_EQ(b.pots[0].amount, C(55));
    EXPECT_FALSE(b.uncalled.has_value());   // the top contribution of 20 is tied
}

TEST(PotCalculateTest, NothingContributedMakesNoPots)
{
    const auto b = calc({0, 0, 0});

    EXPECT_TRUE(b.pots.empty());
    EXPECT_FALSE(b.uncalled.has_value());
}

TEST(PotCalculateTest, MismatchedInputsAndNoContendersAreErrors)
{
    const auto c = chips({10, 10});
    const bool one[] = {false};
    const bool allFolded[] = {true, true};

    EXPECT_EQ(PotManager::calculate(c, one).error(), PotError::SizeMismatch);
    EXPECT_EQ(PotManager::calculate(c, allFolded).error(), PotError::NoContenders);
}

TEST(PotCalculateTest, RandomLedgersAlwaysBalanceAndNeverMakeAFolderEligible)
{
    poker::common::SeededRandomProvider random(2024);
    for (int round = 0; round < 3000; ++round)
    {
        const std::size_t n = 2 + random.nextBelow(8);
        std::vector<std::int64_t> contributions;
        std::vector<int> folded;
        bool anyLive = false;
        for (std::size_t i = 0; i < n; ++i)
        {
            const bool f = random.nextBelow(3) == 0;
            // A player still in the hand has always put chips in; only a folder may have put in none.
            contributions.push_back(static_cast<std::int64_t>(f && random.nextBelow(4) == 0 ? 0 : 1 + random.nextBelow(300)));
            folded.push_back(f ? 1 : 0);
            anyLive = anyLive || !f;
        }
        if (!anyLive)
        {
            folded[0] = 0;
            contributions[0] = std::max<std::int64_t>(contributions[0], 1);
        }

        const auto b = calc(contributions, folded);

        ASSERT_EQ(potTotal(b), std::accumulate(contributions.begin(), contributions.end(), std::int64_t{0}))
            << "round " << round;
        std::size_t previousEligible = n + 1;
        for (const auto& pot : b.pots)
        {
            ASSERT_GT(pot.amount.value(), 0);
            ASSERT_FALSE(pot.eligibleSeats.empty());
            ASSERT_LT(pot.eligibleSeats.size(), previousEligible + 1);
            previousEligible = pot.eligibleSeats.size();
            for (const std::size_t seat : pot.eligibleSeats) { ASSERT_EQ(folded[seat], 0); }
        }
    }
}

// ---------------------------------------------------------------- settle

TEST(PotSettleTest, TheBestHandWinsTheWholePot)
{
    const Hands hands{hand(WEAK), hand(STRONG), hand(MEDIUM_A)};

    const auto result = PotManager::settle(calc({100, 100, 100}), hands, 0);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().payouts, chips({0, 300, 0}));
}

TEST(PotSettleTest, ASmallStackWinsOnlyTheMainPot)
{
    // Seat 0 (best hand) is all-in for 50; seats 1 and 2 play on for 150.
    const Hands hands{hand(STRONG), hand(MEDIUM_A), hand(WEAK)};

    const auto result = PotManager::settle(calc({50, 150, 150}), hands, 2);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().payouts, chips({150, 200, 0}));   // main 150 to seat 0, side 200 to seat 1
}

TEST(PotSettleTest, AFoldedPlayerWithTheBestCardsWinsNothing)
{
    Hands hands{std::nullopt, hand(MEDIUM_A), hand(WEAK)};   // seat 0 folded

    const auto result = PotManager::settle(calc({60, 100, 100}, {1, 0, 0}), hands, 0);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().payouts, chips({0, 260, 0}));
}

TEST(PotSettleTest, TiedWinnersSplitEvenly)
{
    const Hands hands{hand(MEDIUM_A), hand(MEDIUM_B), hand(WEAK)};

    const auto result = PotManager::settle(calc({100, 100, 100}), hands, 2);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().payouts, chips({150, 150, 0}));
}

TEST(PotSettleTest, TheOddChipGoesToTheFirstWinnerLeftOfTheDealer)
{
    const Hands hands{hand(MEDIUM_A), hand(WEAK), hand(MEDIUM_B), hand(WEAK)};
    const auto breakdown = calc({0, 0, 0, 0});
    ASSERT_TRUE(breakdown.pots.empty());

    // Pot of 101: seats 0 and 2 tie. Dealer is seat 1, so seat 2 is first to its left.
    const auto result = PotManager::settle(calc({50, 1, 50, 0}, {0, 1, 0, 1}), hands, 1);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().payouts, chips({50, 0, 51, 0}));
}

TEST(PotSettleTest, TheDealerIsLastInLineForTheOddChip)
{
    const Hands hands{hand(MEDIUM_A), hand(WEAK), hand(MEDIUM_B)};

    // Seats 0 (dealer) and 2 tie for 101 chips: seat 2 is first left of the dealer.
    const auto result = PotManager::settle(calc({50, 1, 50}, {0, 1, 0}), hands, 0);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().payouts, chips({50, 0, 51}));
}

TEST(PotSettleTest, ThreeWaySplitDistributesTheRemainderOneChipEach)
{
    const Hands hands{hand(MEDIUM_A), hand(MEDIUM_B), hand("9c 8h 7d 6c 5s"), std::nullopt};
    const auto ledger = calc({33, 33, 33, 1}, {0, 0, 0, 1});   // a pot of 100 among three tied winners

    const auto dealerZero = PotManager::settle(ledger, hands, 0);   // seat 1 is first left of the dealer
    ASSERT_TRUE(dealerZero);
    EXPECT_EQ(dealerZero.value().payouts, chips({33, 34, 33, 0}));

    const auto dealerTwo = PotManager::settle(ledger, hands, 2);    // seat 0 is first left of the dealer
    ASSERT_TRUE(dealerTwo);
    EXPECT_EQ(dealerTwo.value().payouts, chips({34, 33, 33, 0}));
}

TEST(PotSettleTest, EachPotSplitsItsOddChipIndependently)
{
    // Seats 0 and 1 tie everywhere. Main pot 3 x 33 = 99?  Build explicit amounts instead:
    // contributions 11 / 22 / 22: main 33 (odd), side 22 for seats 1 and 2.
    const Hands hands{hand(MEDIUM_A), hand(MEDIUM_B), hand(WEAK)};

    const auto result = PotManager::settle(calc({11, 22, 22}), hands, 2);

    ASSERT_TRUE(result);
    // Main pot 33 splits 17 (seat 0, first left of dealer 2) / 16 (seat 1); side pot 22 goes to seat 1.
    EXPECT_EQ(result.value().payouts, chips({17, 38, 0}));
}

TEST(PotSettleTest, TheUncalledBetIsReturnedToItsOwner)
{
    const Hands hands{hand(WEAK), hand(STRONG)};

    const auto result = PotManager::settle(calc({100, 60}), hands, 0);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().payouts, chips({40, 120}));
}

TEST(PotSettleTest, ALonePotWinnerNeedsNoEvaluatedHand)
{
    const Hands hands{std::nullopt, std::nullopt, std::nullopt};

    const auto result = PotManager::settle(calc({10, 20, 20}, {1, 1, 0}), hands, 0);

    ASSERT_TRUE(result);
    EXPECT_EQ(result.value().payouts, chips({0, 0, 50}));
}

TEST(PotSettleTest, ContestedPotsNeedEveryEligibleHand)
{
    const Hands hands{hand(STRONG), std::nullopt};

    const auto result = PotManager::settle(calc({100, 100}), hands, 0);

    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), PotError::MissingHand);
}

TEST(PotSettleTest, InvalidDealerSeatIsAnError)
{
    const Hands hands{hand(STRONG), hand(WEAK)};

    EXPECT_EQ(PotManager::settle(calc({100, 100}), hands, 5).error(), PotError::InvalidSeat);
}

TEST(PotSettleTest, RandomShowdownsPayOutExactlyWhatWasContributed)
{
    poker::common::SeededRandomProvider random(99);
    const std::vector<const char*> pool{STRONG, MEDIUM_A, MEDIUM_B, WEAK, "Ks Kd 5c 5h 2d", "Ac Kc 9c 5c 3c"};
    for (int round = 0; round < 2000; ++round)
    {
        const std::size_t n = 2 + random.nextBelow(8);
        std::vector<std::int64_t> contributions;
        std::vector<int> folded;
        Hands hands;
        for (std::size_t i = 0; i < n; ++i)
        {
            contributions.push_back(static_cast<std::int64_t>(1 + random.nextBelow(200)));
            const bool f = i != 0 && random.nextBelow(3) == 0;
            folded.push_back(f ? 1 : 0);
            hands.push_back(f ? std::nullopt : std::optional<HandEvaluationResult>(hand(pool[random.nextBelow(pool.size())])));
        }

        const auto result = PotManager::settle(calc(contributions, folded), hands, random.nextBelow(n));

        ASSERT_TRUE(result) << "round " << round;
        std::int64_t paid = 0;
        for (const auto& payout : result.value().payouts) { paid += payout.value(); }
        ASSERT_EQ(paid, std::accumulate(contributions.begin(), contributions.end(), std::int64_t{0}));
        for (std::size_t i = 0; i < n; ++i)
        {
            if (folded[i] == 1 && !(result.value().breakdown.uncalled && result.value().breakdown.uncalled->seat == i))
            {
                ASSERT_EQ(result.value().payouts[i], C(0)) << "a folded player was paid";
            }
        }
    }
}

// ---------------------------------------------------------------- pay

TEST(PotPayTest, AddsEachPayoutToTheMatchingStack)
{
    std::vector<Player> players;
    for (std::uint32_t i = 1; i <= 3; ++i) { players.emplace_back(PlayerId(i), "P", PlayerType::Human, C(100)); }

    PotManager::pay(players, chips({0, 50, 7}));

    EXPECT_EQ(players[0].getChipBalance(), C(100));
    EXPECT_EQ(players[1].getChipBalance(), C(150));
    EXPECT_EQ(players[2].getChipBalance(), C(107));
}

TEST(PotPayTest, MismatchedSizesAreRejected)
{
    std::vector<Player> players;
    players.emplace_back(PlayerId(1), "P", PlayerType::Human, C(100));

    EXPECT_THROW(PotManager::pay(players, chips({1, 2})), std::invalid_argument);
}
