#pragma once

#include "poker/common/Result.hpp"
#include "poker/domain/Card.hpp"

#include <cstddef>
#include <limits>
#include <vector>

namespace poker::domain
{
    enum class HandError
    {
        DuplicateCard,
        HandFull,
        CardNotFound
    };

    /// A collection of cards with no repeated card and an optional size limit.
    /// Used for a player's private cards and for community cards. It does not
    /// classify poker hands; that is the evaluator's job.
    class Hand
    {
    public:
        static constexpr std::size_t UNLIMITED = std::numeric_limits<std::size_t>::max();

        /// A hand with no size limit.
        Hand() = default;

        /// A hand that holds at most `capacity` cards.
        explicit Hand(std::size_t capacity) : capacity_(capacity) {}

        /// Fails with DuplicateCard or HandFull; the hand is unchanged on failure.
        [[nodiscard]] common::Result<void, HandError> addCard(const Card& card);

        /// Fails with CardNotFound; the hand is unchanged on failure.
        [[nodiscard]] common::Result<void, HandError> removeCard(const Card& card);

        [[nodiscard]] const std::vector<Card>& getCards() const noexcept { return cards_; }
        [[nodiscard]] std::size_t size() const noexcept { return cards_.size(); }
        [[nodiscard]] bool empty() const noexcept { return cards_.empty(); }
        [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
        [[nodiscard]] bool contains(const Card& card) const noexcept;

        void clear() noexcept { cards_.clear(); }

    private:
        std::vector<Card> cards_;
        std::size_t capacity_ = UNLIMITED;
    };
}
