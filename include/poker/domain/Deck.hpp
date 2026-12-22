#pragma once

#include "poker/common/IRandomProvider.hpp"
#include "poker/common/Result.hpp"
#include "poker/domain/Card.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace poker::domain
{
    enum class DeckError
    {
        Empty,          ///< No undealt cards remain.
        DuplicateCard,  ///< A card list contained the same card twice.
        NotDealt        ///< A card to return is not one this deck has dealt.
    };

    /// A standard 52-card deck. Owns its cards and guarantees that a card is
    /// never handed out twice until reset(). Knows nothing about players,
    /// variants, or betting.
    class Deck
    {
    public:
        static constexpr std::size_t DECK_SIZE = 52;

        /// A fresh deck in a fixed, unshuffled order.
        Deck();

        /// A deck whose first cards are exactly `topCards` (in order); the
        /// remaining cards follow in standard order. For deterministic tests
        /// and scenarios. Fails with DuplicateCard if `topCards` repeats a card.
        [[nodiscard]] static common::Result<Deck, DeckError> stacked(const std::vector<Card>& topCards);

        /// Shuffles the undealt cards only (Fisher-Yates over nextBelow()).
        /// Cards already drawn are unaffected.
        void shuffle(common::IRandomProvider& random);

        /// Puts dealt cards back into the stock behind the cards already waiting there, shuffled
        /// among themselves (Five-Card Draw reshuffles the muck this way, DECISIONS.md D-08).
        /// Cards still in the stock are drawn first. Fails, changing nothing, if a card repeats or
        /// has not been dealt.
        [[nodiscard]] common::Result<void, DeckError> returnToStock(std::span<const Card> cards,
                                                                    common::IRandomProvider& random);

        /// Removes and returns the next card, or DeckError::Empty.
        [[nodiscard]] common::Result<Card, DeckError> drawCard();

        [[nodiscard]] std::size_t remainingCards() const noexcept { return cards_.size() - nextCardIndex_; }

        /// Restores a complete, unshuffled 52-card deck.
        void reset();

    private:
        /// Fisher-Yates over [first, size).
        void shuffleFrom(std::size_t first, common::IRandomProvider& random);

        std::vector<Card> cards_;
        std::size_t nextCardIndex_ = 0;
    };
}
