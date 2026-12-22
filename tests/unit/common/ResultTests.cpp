#include "poker/common/Result.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

using poker::common::Result;

TEST(ResultTest, SuccessHoldsValue)
{
    const auto result = Result<int, std::string>::success(42);

    EXPECT_TRUE(result.hasValue());
    EXPECT_TRUE(static_cast<bool>(result));
    EXPECT_EQ(result.value(), 42);
}

TEST(ResultTest, FailureHoldsError)
{
    const auto result = Result<int, std::string>::failure("boom");

    EXPECT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), "boom");
}

TEST(ResultTest, WorksWhenValueAndErrorTypesMatch)
{
    const auto ok = Result<int, int>::success(1);
    const auto bad = Result<int, int>::failure(2);

    EXPECT_TRUE(ok.hasValue());
    EXPECT_EQ(ok.value(), 1);
    EXPECT_FALSE(bad.hasValue());
    EXPECT_EQ(bad.error(), 2);
}

TEST(ResultTest, ValueOnFailureIsAProgrammerError)
{
    const auto result = Result<int, std::string>::failure("boom");

    EXPECT_THROW((void)result.value(), std::logic_error);
}

TEST(ResultTest, ErrorOnSuccessIsAProgrammerError)
{
    const auto result = Result<int, std::string>::success(1);

    EXPECT_THROW((void)result.error(), std::logic_error);
}

TEST(ResultTest, ValueOrReturnsFallbackOnlyOnFailure)
{
    EXPECT_EQ((Result<int, std::string>::success(5).valueOr(9)), 5);
    EXPECT_EQ((Result<int, std::string>::failure("x").valueOr(9)), 9);
}

TEST(ResultTest, ValueCanBeMovedOut)
{
    auto result = Result<std::string, int>::success("hello");

    const std::string moved = std::move(result).value();

    EXPECT_EQ(moved, "hello");
}

TEST(ResultVoidTest, SuccessHasNoError)
{
    const auto result = Result<void, std::string>::success();

    EXPECT_TRUE(result.hasValue());
    EXPECT_TRUE(static_cast<bool>(result));
    EXPECT_THROW((void)result.error(), std::logic_error);
}

TEST(ResultVoidTest, FailureCarriesError)
{
    const auto result = Result<void, std::string>::failure("nope");

    EXPECT_FALSE(result.hasValue());
    EXPECT_EQ(result.error(), "nope");
}
