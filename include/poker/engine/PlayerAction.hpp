#pragma once

#include "poker/domain/ChipAmount.hpp"
#include "poker/domain/PlayerId.hpp"

#include <variant>

namespace poker::engine
{
    // The alternatives of a player action. They are plain values, not a command
    // class hierarchy (DECISIONS.md D-15). The engine validates every action.
    struct Fold {};
    struct Check {};
    struct Call {};

    /// An opening wager of `amount` chips when no wager is outstanding.
    struct Bet
    {
        domain::ChipAmount amount;
    };

    /// A raise TO a total bet level of `raiseTo` chips for the round. It is a
    /// total level, not an increment; the two must never be mixed (GAME_RULES.md §6.8).
    struct Raise
    {
        domain::ChipAmount raiseTo;
    };

    struct AllIn {};

    using ActionKind = std::variant<Fold, Check, Call, Bet, Raise, AllIn>;

    /// An immutable request from a player.
    struct PlayerAction
    {
        domain::PlayerId playerId;
        ActionKind action;
    };
}
