// Seeded randomized invariant tests. The seed is recorded in every failure
// message so a failing run can be reproduced exactly (TESTING_STRATEGY.md §13).

#include "poker/common/SeededRandomProvider.hpp"
#include "poker/domain/Deck.hpp"
#include "poker/evaluation/HandComparator.hpp"
#include "poker/evaluation/HandEvaluator.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <vector>

using namespace poker::evaluation;
using poker::common::SeededRandomProvider;
using poker::domain::Card;
using poker::domain::Deck;

namespace
{
    constexpr std::uint64_t SEED = 20260101;

    std::vector<Card> dealCards(Deck& deck, std::size_t count)
    {
        std::vector<Card> cards;
        for (std::size_t i = 0; i < count; ++i)
        {
            cards.push_back(deck.drawCard().value());
        }
        return cards;
    }

    HandEvaluationResult randomHand(SeededRandomProvider& random)
    {
        Deck deck;
        deck.shuffle(random);
        const auto c = dealCards(deck, 5);
        return HandEvaluator::evaluate({c[0], c[1], c[2], c[3], c[4]});
    }

    ComparisonResult flip(ComparisonResult result)
    {
        switch (result)
        {
        case ComparisonResult::FirstWins: return ComparisonResult::SecondWins;
        case ComparisonResult::SecondWins: return ComparisonResult::FirstWins;
        case ComparisonResult::Tie: return ComparisonResult::Tie;
        }
        return result;
    }
}

TEST(HandEvaluatorInvariantTest, ComparisonIsAntisymmetricAndReflexive)
{
    SCOPED_TRACE("seed=" + std::to_string(SEED));
    SeededRandomProvider random(SEED);

    for (int i = 0; i < 3000; ++i)
    {
        const auto a = randomHand(random);
        const auto b = randomHand(random);

        EXPECT_EQ(HandComparator::compare(a, b), flip(HandComparator::compare(b, a)));
        EXPECT_EQ(HandComparator::compare(a, a), ComparisonResult::Tie);
    }
}

TEST(HandEvaluatorInvariantTest, ComparisonIsTransitive)
{
    SCOPED_TRACE("seed=" + std::to_string(SEED));
    SeededRandomProvider random(SEED + 1);
    std::vector<HandEvaluationResult> hands;
    for (int i = 0; i < 40; ++i)
    {
        hands.push_back(randomHand(random));
    }

    const auto beats = [](const HandEvaluationResult& x, const HandEvaluationResult& y) {
        return HandComparator::compare(x, y) == ComparisonResult::FirstWins;
    };
    for (const auto& x : hands)
    for (const auto& y : hands)
    for (const auto& z : hands)
    {
        if (beats(x, y) && beats(y, z))
        {
            EXPECT_TRUE(beats(x, z));
        }
    }
}

TEST(HandEvaluatorInvariantTest, FiveCardResultIsIndependentOfCardOrder)
{
    SeededRandomProvider random(SEED + 2);

    for (int i = 0; i < 1000; ++i)
    {
        SCOPED_TRACE("seed=" + std::to_string(SEED + 2) + " iteration=" + std::to_string(i));
        Deck deck;
        deck.shuffle(random);
        auto cards = dealCards(deck, 5);
        const auto original = HandEvaluator::evaluate({cards[0], cards[1], cards[2], cards[3], cards[4]});

        std::reverse(cards.begin(), cards.end());
        const auto reversed = HandEvaluator::evaluate({cards[0], cards[1], cards[2], cards[3], cards[4]});

        EXPECT_EQ(HandComparator::compare(original, reversed), ComparisonResult::Tie);
        EXPECT_EQ(original.getCategory(), reversed.getCategory());
    }
}

TEST(HandEvaluatorInvariantTest, BestOfSevenIsAtLeastAsStrongAsEveryFiveCardSubset)
{
    SeededRandomProvider random(SEED + 3);

    for (int i = 0; i < 300; ++i)
    {
        SCOPED_TRACE("seed=" + std::to_string(SEED + 3) + " iteration=" + std::to_string(i));
        Deck deck;
        deck.shuffle(random);
        const auto seven = dealCards(deck, 7);
        const auto best = HandEvaluator::bestOf(seven);
        ASSERT_TRUE(best);

        // Independent subset enumeration by leaving out two cards.
        for (std::size_t skipA = 0; skipA < 7; ++skipA)
        for (std::size_t skipB = skipA + 1; skipB < 7; ++skipB)
        {
            std::vector<Card> five;
            for (std::size_t k = 0; k < 7; ++k)
            {
                if (k != skipA && k != skipB) { five.push_back(seven[k]); }
            }
            const auto subset = HandEvaluator::evaluate({five[0], five[1], five[2], five[3], five[4]});
            EXPECT_NE(HandComparator::compare(subset, best.value()), ComparisonResult::FirstWins);
        }
    }
}

TEST(HandEvaluatorInvariantTest, BestOfSevenIsIndependentOfCardOrder)
{
    SeededRandomProvider random(SEED + 4);

    for (int i = 0; i < 300; ++i)
    {
        SCOPED_TRACE("seed=" + std::to_string(SEED + 4) + " iteration=" + std::to_string(i));
        Deck deck;
        deck.shuffle(random);
        auto seven = dealCards(deck, 7);
        const auto first = HandEvaluator::bestOf(seven);
        std::reverse(seven.begin(), seven.end());
        const auto second = HandEvaluator::bestOf(seven);

        ASSERT_TRUE(first);
        ASSERT_TRUE(second);
        EXPECT_EQ(HandComparator::compare(first.value(), second.value()), ComparisonResult::Tie);
    }
}
