#include "poker/domain/Deck.hpp"

#include <algorithm>
#include <utility>

namespace poker::domain
{
    namespace
    {
        std::vector<Card> makeStandardCards()
        {
            std::vector<Card> cards;
            cards.reserve(Deck::DECK_SIZE);
            for (const Suit suit : ALL_SUITS)
            {
                for (const Rank rank : ALL_RANKS)
                {
                    cards.emplace_back(suit, rank);
                }
            }
            return cards;
        }
    }

    Deck::Deck() : cards_(makeStandardCards()) {}

    common::Result<Deck, DeckError> Deck::stacked(const std::vector<Card>& topCards)
    {
        for (std::size_t i = 0; i < topCards.size(); ++i)
        {
            for (std::size_t j = i + 1; j < topCards.size(); ++j)
            {
                if (topCards[i] == topCards[j])
                {
                    return common::Result<Deck, DeckError>::failure(DeckError::DuplicateCard);
                }
            }
        }

        Deck deck;
        std::vector<Card> ordered = topCards;
        for (const Card& card : makeStandardCards())
        {
            if (std::find(topCards.begin(), topCards.end(), card) == topCards.end())
            {
                ordered.push_back(card);
            }
        }
        deck.cards_ = std::move(ordered);
        return common::Result<Deck, DeckError>::success(std::move(deck));
    }

    void Deck::shuffle(common::IRandomProvider& random)
    {
        // Fisher-Yates over the undealt range [nextCardIndex_, size).
        for (std::size_t last = cards_.size() - 1; last > nextCardIndex_; --last)
        {
            const std::size_t pick = nextCardIndex_ + random.nextBelow(last - nextCardIndex_ + 1);
            std::swap(cards_[last], cards_[pick]);
        }
    }

    common::Result<Card, DeckError> Deck::drawCard()
    {
        if (nextCardIndex_ >= cards_.size())
        {
            return common::Result<Card, DeckError>::failure(DeckError::Empty);
        }
        return common::Result<Card, DeckError>::success(cards_[nextCardIndex_++]);
    }

    void Deck::reset()
    {
        cards_ = makeStandardCards();
        nextCardIndex_ = 0;
    }
}
