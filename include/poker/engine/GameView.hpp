#pragma once

#include "poker/domain/Card.hpp"
#include "poker/domain/ChipAmount.hpp"
#include "poker/domain/Player.hpp"
#include "poker/engine/GamePhase.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace poker::engine
{
    /// What everyone at the table may see about one player. Hole cards appear
    /// only in `revealedCards`, and only after a showdown (DECISIONS.md D-09).
    struct PublicPlayerInfo
    {
        domain::PlayerId id;
        std::string name;
        domain::ChipAmount chips;
        domain::HandStatus handStatus;
        domain::SeatStatus seatStatus;
        std::size_t cardCount;
        std::optional<std::vector<domain::Card>> revealedCards;
        bool isDealer = false;
        bool isSmallBlind = false;
        bool isBigBlind = false;
    };

    /// Information safe to show every participant. Contains no private cards.
    struct PublicGameView
    {
        std::size_t handNumber;
        GamePhase phase;
        std::vector<domain::Card> communityCards;
        std::vector<PublicPlayerInfo> players;   ///< In seat order.
        std::optional<domain::PlayerId> currentPlayer;
    };

    /// The public view plus the requesting player's own hole cards, and no one else's.
    struct PlayerGameView
    {
        PublicGameView publicView;
        domain::PlayerId viewer;
        std::vector<domain::Card> holeCards;
    };
}
