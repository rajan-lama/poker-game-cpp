#include "poker/domain/Hand.hpp"

#include <algorithm>

namespace poker::domain
{
    bool Hand::contains(const Card& card) const noexcept
    {
        return std::find(cards_.begin(), cards_.end(), card) != cards_.end();
    }

    common::Result<void, HandError> Hand::addCard(const Card& card)
    {
        using R = common::Result<void, HandError>;
        if (contains(card))
        {
            return R::failure(HandError::DuplicateCard);
        }
        if (cards_.size() >= capacity_)
        {
            return R::failure(HandError::HandFull);
        }
        cards_.push_back(card);
        return R::success();
    }

    common::Result<void, HandError> Hand::removeCard(const Card& card)
    {
        using R = common::Result<void, HandError>;
        const auto it = std::find(cards_.begin(), cards_.end(), card);
        if (it == cards_.end())
        {
            return R::failure(HandError::CardNotFound);
        }
        cards_.erase(it);
        return R::success();
    }
}
