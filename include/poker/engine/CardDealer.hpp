#pragma once

#include "poker/common/Result.hpp"
#include "poker/domain/Deck.hpp"
#include "poker/domain/Hand.hpp"

#include <cstddef>
#include <span>

namespace poker::engine
{
    enum class DealError
    {
        DeckExhausted,    ///< Not enough undealt cards for the whole operation.
        HandFull,         ///< A destination hand cannot hold the requested cards.
        InvalidArgument   ///< Null hand, or a dealt card already present in a hand.
    };

    /// Distributes cards from a deck into hands. It follows instructions (how many
    /// cards, to whom, in what order) and never decides who wins. Each operation
    /// checks that it can complete before dealing anything, so a failed call
    /// leaves the deck and hands unchanged.
    class CardDealer
    {
    public:
        /// Deals `cardsPerPlayer` cards to each hand, one card at a time, going
        /// around in the order given. The caller orders the hands from the seat
        /// left of the dealer to the dealer.
        [[nodiscard]] static common::Result<void, DealError> dealPrivateCards(
            domain::Deck& deck, std::span<domain::Hand* const> hands, std::size_t cardsPerPlayer);

        /// Burns one card, then deals `count` cards to the community hand
        /// (GAME_RULES.md §10.2). Burned cards are never exposed.
        [[nodiscard]] static common::Result<void, DealError> dealCommunityCards(
            domain::Deck& deck, domain::Hand& community, std::size_t count);
    };
}
