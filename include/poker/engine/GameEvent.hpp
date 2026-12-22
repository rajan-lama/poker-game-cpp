#pragma once

#include "poker/domain/Card.hpp"
#include "poker/domain/PlayerId.hpp"
#include "poker/engine/GamePhase.hpp"

#include <cstddef>
#include <optional>
#include <variant>
#include <vector>

namespace poker::engine
{
    // Event payloads. The engine returns the events each operation produced; there
    // are no subscriptions (DECISIONS.md D-15). Private information travels only in
    // events addressed to one player.

    struct HandStarted
    {
        std::size_t handNumber;
        domain::PlayerId dealer;
        domain::PlayerId smallBlind;
        domain::PlayerId bigBlind;
    };

    /// Addressed to `player` only: it carries that player's hole cards.
    struct PrivateCardsDealt
    {
        domain::PlayerId player;
        std::vector<domain::Card> cards;
    };

    struct PhaseChanged
    {
        GamePhase from;
        GamePhase to;
    };

    /// Only the newly revealed cards.
    struct CommunityCardsRevealed
    {
        std::vector<domain::Card> cards;
    };

    struct PlayerToAct
    {
        domain::PlayerId player;
    };

    struct PlayerFolded
    {
        domain::PlayerId player;
    };

    struct RevealedHand
    {
        domain::PlayerId player;
        std::vector<domain::Card> cards;
    };

    /// All remaining hands are revealed at showdown (DECISIONS.md D-09).
    struct ShowdownStarted
    {
        std::vector<RevealedHand> hands;
    };

    /// Everyone else folded. The winner's cards are not revealed.
    struct HandEndedWithoutShowdown
    {
        domain::PlayerId winner;
    };

    struct HandCompleted
    {
        std::size_t handNumber;
    };

    using EventData = std::variant<HandStarted, PrivateCardsDealt, PhaseChanged, CommunityCardsRevealed,
                                   PlayerToAct, PlayerFolded, ShowdownStarted, HandEndedWithoutShowdown,
                                   HandCompleted>;

    struct GameEvent
    {
        EventData data;
        std::optional<domain::PlayerId> recipient;   ///< Empty for public events.

        [[nodiscard]] static GameEvent publicEvent(EventData data)
        {
            return GameEvent{std::move(data), std::nullopt};
        }

        [[nodiscard]] static GameEvent privateEvent(domain::PlayerId recipient, EventData data)
        {
            return GameEvent{std::move(data), recipient};
        }

        [[nodiscard]] bool isPublic() const noexcept { return !recipient.has_value(); }

        [[nodiscard]] bool isVisibleTo(domain::PlayerId viewer) const noexcept
        {
            return isPublic() || *recipient == viewer;
        }
    };
}
