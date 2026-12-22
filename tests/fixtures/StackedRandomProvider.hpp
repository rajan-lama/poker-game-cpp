#pragma once

#include "poker/common/IRandomProvider.hpp"
#include "poker/domain/Card.hpp"
#include "poker/domain/Deck.hpp"

#include "TestCards.hpp"

#include <algorithm>
#include <deque>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace poker::testing
{
    /// A random provider that makes Deck::shuffle produce exactly the decks you ask for, so
    /// scenario tests can fix every card while the engine runs unchanged.
    ///
    /// Each deck is given as its top cards in the order they will be drawn; the remaining cards
    /// follow in standard order. Deck::shuffle is Fisher-Yates over a fresh deck, so the provider
    /// replays it backwards: for each position from the last to the second it answers with the
    /// index of the card that belongs there. It checks the bounds it is asked for, so a change in
    /// the shuffle algorithm fails loudly instead of silently giving a different deck.
    ///
    /// Throws std::logic_error if the engine shuffles more often than decks were supplied.
    class StackedRandomProvider final : public common::IRandomProvider
    {
    public:
        explicit StackedRandomProvider(std::vector<std::vector<domain::Card>> decks) : decks_(std::move(decks)) {}

        [[nodiscard]] std::size_t nextBelow(std::size_t bound) override
        {
            if (picks_.empty())
            {
                if (nextDeck_ >= decks_.size()) { throw std::logic_error("StackedRandomProvider: no more decks"); }
                plan(decks_[nextDeck_++]);
            }
            const auto [expectedBound, pick] = picks_.front();
            picks_.pop_front();
            if (bound != expectedBound) { throw std::logic_error("StackedRandomProvider: unexpected shuffle bound"); }
            return pick;
        }

    private:
        static std::vector<domain::Card> standardOrder()
        {
            domain::Deck deck;
            std::vector<domain::Card> cards;
            while (auto card = deck.drawCard()) { cards.push_back(card.value()); }
            return cards;
        }

        void plan(const std::vector<domain::Card>& top)
        {
            std::vector<domain::Card> array = standardOrder();
            std::vector<domain::Card> target = top;
            for (const auto& card : array)
            {
                if (std::find(top.begin(), top.end(), card) == top.end()) { target.push_back(card); }
            }
            if (target.size() != array.size()) { throw std::logic_error("StackedRandomProvider: duplicate card in the stack"); }

            for (std::size_t last = array.size() - 1; last > 0; --last)
            {
                const auto at = std::find(array.begin(), array.begin() + static_cast<std::ptrdiff_t>(last) + 1, target[last]);
                const auto index = static_cast<std::size_t>(at - array.begin());
                std::swap(array[last], array[index]);
                picks_.push_back({last + 1, index});
            }
        }

        std::vector<std::vector<domain::Card>> decks_;
        std::size_t nextDeck_ = 0;
        std::deque<std::pair<std::size_t, std::size_t>> picks_;
    };

    /// The top of a deck for one Hold'em or Omaha hand: hole cards dealt one at a time starting
    /// left of the dealer, then burn + flop, burn + turn, burn + river. Burn cards are fillers.
    /// `holesBySeat[seat]` is that seat's hole cards, for example "As Kd".
    inline std::vector<domain::Card> handDeck(const std::vector<std::string_view>& holesBySeat, std::string_view board,
                                              std::size_t dealerSeat = 0)
    {
        const std::size_t seats = holesBySeat.size();
        std::vector<std::vector<domain::Card>> holes;
        for (const auto text : holesBySeat) { holes.push_back(cards(text)); }
        const auto boardCards = cards(board);
        if (boardCards.size() != 5) { throw std::invalid_argument("handDeck: the board needs five cards"); }

        std::vector<domain::Card> top;
        for (std::size_t round = 0; round < holes[0].size(); ++round)
        {
            for (std::size_t i = 1; i <= seats; ++i) { top.push_back(holes[(dealerSeat + i) % seats][round]); }
        }

        std::vector<domain::Card> used = top;
        used.insert(used.end(), boardCards.begin(), boardCards.end());
        std::vector<domain::Card> fillers;
        domain::Deck deck;
        while (auto card = deck.drawCard())
        {
            if (std::find(used.begin(), used.end(), card.value()) == used.end()) { fillers.push_back(card.value()); }
        }
        std::size_t filler = 0;
        const auto burn = [&] { top.push_back(fillers[filler++]); };

        burn();
        top.insert(top.end(), boardCards.begin(), boardCards.begin() + 3);
        burn();
        top.push_back(boardCards[3]);
        burn();
        top.push_back(boardCards[4]);
        return top;
    }

    /// The top of a deck for one Five-Card Draw hand: five cards each, one at a time starting left of
    /// the dealer, then `replacements` in the order the draws take them (no burn cards in Draw).
    inline std::vector<domain::Card> drawDeck(const std::vector<std::string_view>& holesBySeat,
                                              std::string_view replacements, std::size_t dealerSeat = 0)
    {
        const std::size_t seats = holesBySeat.size();
        std::vector<std::vector<domain::Card>> holes;
        for (const auto text : holesBySeat) { holes.push_back(cards(text)); }
        std::vector<domain::Card> top;
        for (std::size_t round = 0; round < 5; ++round)
        {
            for (std::size_t i = 1; i <= seats; ++i) { top.push_back(holes[(dealerSeat + i) % seats][round]); }
        }
        const auto extra = cards(replacements);
        top.insert(top.end(), extra.begin(), extra.end());
        return top;
    }
}
