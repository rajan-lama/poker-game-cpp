#include "poker/common/SeededRandomProvider.hpp"

#include <gtest/gtest.h>

#include <array>
#include <stdexcept>
#include <vector>

using poker::common::SeededRandomProvider;

TEST(SeededRandomProviderTest, SameSeedProducesSameSequence)
{
    SeededRandomProvider first(2024);
    SeededRandomProvider second(2024);

    for (int i = 0; i < 1000; ++i)
    {
        EXPECT_EQ(first.nextBelow(52), second.nextBelow(52));
    }
}

TEST(SeededRandomProviderTest, DifferentSeedsProduceDifferentSequences)
{
    SeededRandomProvider first(1);
    SeededRandomProvider second(2);

    bool differs = false;
    for (int i = 0; i < 100 && !differs; ++i)
    {
        differs = first.nextBelow(1000) != second.nextBelow(1000);
    }
    EXPECT_TRUE(differs);
}

TEST(SeededRandomProviderTest, RecordsItsSeed)
{
    EXPECT_EQ(SeededRandomProvider(987654321ULL).seed(), 987654321ULL);
}

TEST(SeededRandomProviderTest, ValuesStayBelowBound)
{
    SeededRandomProvider random(7);

    for (const std::size_t bound : {1U, 2U, 3U, 52U, 1000U})
    {
        for (int i = 0; i < 500; ++i)
        {
            EXPECT_LT(random.nextBelow(bound), bound);
        }
    }
}

TEST(SeededRandomProviderTest, BoundOfOneAlwaysReturnsZero)
{
    SeededRandomProvider random(7);

    for (int i = 0; i < 50; ++i)
    {
        EXPECT_EQ(random.nextBelow(1), 0U);
    }
}

TEST(SeededRandomProviderTest, ZeroBoundIsAProgrammerError)
{
    SeededRandomProvider random(7);

    EXPECT_THROW((void)random.nextBelow(0), std::invalid_argument);
}

TEST(SeededRandomProviderTest, EveryValueInRangeIsReachable)
{
    SeededRandomProvider random(11);
    std::array<int, 6> counts{};

    for (int i = 0; i < 6000; ++i)
    {
        ++counts.at(random.nextBelow(6));
    }

    for (const int count : counts)
    {
        EXPECT_GT(count, 700); // expected ~1000 each; loose bound avoids flakiness
    }
}

TEST(SeededRandomProviderTest, RandomDeviceFactoryProducesUsableProvider)
{
    auto random = SeededRandomProvider::fromRandomDevice();

    EXPECT_LT(random.nextBelow(10), 10U);
}
