#pragma once

#include "poker/domain/Card.hpp"
#include "poker/domain/ChipAmount.hpp"
#include "poker/domain/Player.hpp"
#include "poker/engine/BettingEngine.hpp"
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
        domain::ChipAmount roundBet;           ///< Put in during the current betting round.
        domain::ChipAmount handContribution;   ///< Put in during the whole hand so far.
    };

    /// Information safe to show every participant. Contains no private cards.
    struct PublicGameView
    {
        std::size_t handNumber;
        GamePhase phase;
        std::vector<domain::Card> communityCards;
        std::vector<PublicPlayerInfo> players;   ///< In seat order.
        std::optional<domain::PlayerId> currentPlayer;
        domain::ChipAmount pot;          ///< Chips committed this hand and not yet paid out.
        domain::ChipAmount currentBet;   ///< The level to match in the current betting round.
    };

    /// The public view plus the requesting player's own hole cards, and no one else's.
    struct PlayerGameView
    {
        PublicGameView publicView;
        domain::PlayerId viewer;
        std::vector<domain::Card> holeCards;
        std::optional<LegalActions> legalActions;   ///< Set only when it is the viewer's turn to bet.
    /// Set only when it is the viewer's turn to draw: the most cards they may exchange.
    std::optional<std::size_t> maxDiscards = std::nullopt;
    };
}
