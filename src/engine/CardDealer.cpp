#include "poker/engine/CardDealer.hpp"

namespace poker::engine
{
    using R = common::Result<void, DealError>;

    common::Result<void, DealError> CardDealer::dealPrivateCards(domain::Deck& deck,
                                                                 std::span<domain::Hand* const> hands,
                                                                 std::size_t cardsPerPlayer)
    {
        for (const domain::Hand* hand : hands)
        {
            if (hand == nullptr)
            {
                return R::failure(DealError::InvalidArgument);
            }
            if (hand->size() + cardsPerPlayer > hand->capacity())
            {
                return R::failure(DealError::HandFull);
            }
        }
        if (deck.remainingCards() < hands.size() * cardsPerPlayer)
        {
            return R::failure(DealError::DeckExhausted);
        }

        for (std::size_t round = 0; round < cardsPerPlayer; ++round)
        {
            for (domain::Hand* hand : hands)
            {
                const auto card = deck.drawCard();
                if (!card || !hand->addCard(card.value()))
                {
                    return R::failure(DealError::InvalidArgument);   // impossible for a consistent deck
                }
            }
        }
        return R::success();
    }

    common::Result<void, DealError> CardDealer::dealCommunityCards(domain::Deck& deck, domain::Hand& community,
                                                                   std::size_t count)
    {
        if (community.size() + count > community.capacity())
        {
            return R::failure(DealError::HandFull);
        }
        if (deck.remainingCards() < count + 1)
        {
            return R::failure(DealError::DeckExhausted);
        }

        (void)deck.drawCard();   // burn
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto card = deck.drawCard();
            if (!card || !community.addCard(card.value()))
            {
                return R::failure(DealError::InvalidArgument);   // impossible for a consistent deck
            }
        }
        return R::success();
    }
}
