// Independent oracle for the evaluator: every one of the C(52,5) = 2,598,960
// five-card hands is classified and the totals are compared with the exact,
// well-known combinatorial counts. These numbers do not come from this code.

#include "poker/domain/Deck.hpp"
#include "poker/evaluation/HandEvaluator.hpp"

#include <gtest/gtest.h>

#include <array>
#include <map>
#include <vector>

using namespace poker::evaluation;
using poker::domain::Card;
using poker::domain::Deck;

TEST(HandEvaluatorExhaustiveTest, AllFiveCardHandsMatchKnownCategoryCounts)
{
    Deck deck;
    std::vector<Card> all;
    while (auto drawn = deck.drawCard())
    {
        all.push_back(drawn.value());
    }
    ASSERT_EQ(all.size(), 52U);

    std::map<HandCategory, long> counts;
    long royalFlushes = 0;
    long total = 0;

    for (std::size_t a = 0; a < 52; ++a)
    for (std::size_t b = a + 1; b < 52; ++b)
    for (std::size_t c = b + 1; c < 52; ++c)
    for (std::size_t d = c + 1; d < 52; ++d)
    for (std::size_t e = d + 1; e < 52; ++e)
    {
        const auto result = HandEvaluator::evaluate({all[a], all[b], all[c], all[d], all[e]});
        ++counts[result.getCategory()];
        if (result.displayName() == "Royal Flush")
        {
            ++royalFlushes;
        }
        ++total;
    }

    EXPECT_EQ(total, 2'598'960L);
    EXPECT_EQ(counts[HandCategory::HighCard], 1'302'540L);
    EXPECT_EQ(counts[HandCategory::OnePair], 1'098'240L);
    EXPECT_EQ(counts[HandCategory::TwoPair], 123'552L);
    EXPECT_EQ(counts[HandCategory::ThreeOfAKind], 54'912L);
    EXPECT_EQ(counts[HandCategory::Straight], 10'200L);
    EXPECT_EQ(counts[HandCategory::Flush], 5'108L);
    EXPECT_EQ(counts[HandCategory::FullHouse], 3'744L);
    EXPECT_EQ(counts[HandCategory::FourOfAKind], 624L);
    EXPECT_EQ(counts[HandCategory::StraightFlush], 40L);   // includes the 4 royal flushes
    EXPECT_EQ(royalFlushes, 4L);
}
