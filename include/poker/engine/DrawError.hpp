#pragma once

namespace poker::engine
{
    /// Why a Five-Card Draw exchange was rejected. A rejected exchange changes nothing.
    enum class DrawError
    {
        NoDrawInProgress,   ///< The hand is not in its draw phase.
        UnknownPlayer,      ///< No such player at this table.
        NotPlayersTurn,
        TooManyDiscards,    ///< More cards than GameConfig::maxDrawCards.
        CardNotInHand,      ///< A discarded card is not one of the player's cards.
        DuplicateDiscard    ///< The same card was named twice.
    };
}
