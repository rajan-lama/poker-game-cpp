#pragma once

namespace poker::engine
{
    /// Why a player action was rejected. A rejected action never changes game state.
    enum class ActionError
    {
        NoActiveRound,       ///< No betting round is in progress.
        UnknownPlayer,       ///< No such player at this table.
        InvalidSeat,         ///< The seat does not exist or is not in this hand.
        PlayerCannotAct,     ///< Folded or all-in.
        NotPlayersTurn,
        CannotCheck,         ///< A wager must be matched first.
        NothingToCall,       ///< Nothing is owed; check instead.
        BetNotAllowed,       ///< A wager is already outstanding; raise instead.
        NothingToRaise,      ///< No wager is outstanding; bet instead.
        InvalidAmount,       ///< Zero, or a raise that does not exceed the current bet.
        InsufficientChips,   ///< The player does not hold the chips the action needs.
        BelowMinimum,        ///< Smaller than the minimum bet or raise (and not an all-in).
        AboveMaximum,        ///< Larger than the structure allows (pot limit, fixed limit).
        BettingNotReopened,  ///< Only a short all-in has been made since this player acted.
        RaiseCapReached      ///< Fixed-Limit: no further raises this round.
    };
}
