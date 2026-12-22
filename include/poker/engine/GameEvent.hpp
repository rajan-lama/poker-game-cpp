#pragma once

#include "poker/domain/Card.hpp"
#include "poker/domain/PlayerId.hpp"
#include "poker/domain/ChipAmount.hpp"
#include "poker/engine/GamePhase.hpp"
#include "poker/engine/PlayerAction.hpp"

#include <cstddef>
#include <optional>
#include <string>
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

    /// A validated action. `committed` is what the action moved from the stack
    /// (the amount of a call, or the extra chips of a raise), not the new bet level.
    struct PlayerActed
    {
        domain::PlayerId player;
        ActionKind action;
        domain::ChipAmount committed;
        bool allIn;
    };

    enum class ForcedBetKind
    {
        Ante,
        SmallBlind,
        BigBlind
    };

    /// `amount` is what was actually posted; a short stack posts less and is all-in.
    struct ForcedBetPosted
    {
        domain::PlayerId player;
        ForcedBetKind kind;
        domain::ChipAmount amount;
    };

    struct RevealedHand
    {
        domain::PlayerId player;
        std::vector<domain::Card> cards;
        std::string handName;   ///< For example "Full House".
    };

    /// A bet nobody matched goes back to the player who made it.
    struct UncalledBetReturned
    {
        domain::PlayerId player;
        domain::ChipAmount amount;
    };

    /// `potIndex` 0 is the main pot, later indices are side pots.
    struct PotAwarded
    {
        std::size_t potIndex;
        domain::PlayerId player;
        domain::ChipAmount amount;
    };

    struct PlayerEliminated
    {
        domain::PlayerId player;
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

    /// Public: how many cards a player exchanged (never which ones). Zero means "stands pat".
    struct PlayerDrew
    {
        domain::PlayerId player;
        std::size_t count;
    };

    /// Addressed to `player` only: the replacement cards just received.
    struct DrawCardsReceived
    {
        domain::PlayerId player;
        std::vector<domain::Card> cards;
    };

    using EventData = std::variant<HandStarted, PrivateCardsDealt, ForcedBetPosted, PhaseChanged,
                                   CommunityCardsRevealed, PlayerToAct, PlayerActed, ShowdownStarted,
                                   HandEndedWithoutShowdown, UncalledBetReturned, PotAwarded, PlayerEliminated,
                                   HandCompleted, PlayerDrew, DrawCardsReceived>;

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
