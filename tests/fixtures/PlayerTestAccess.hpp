#pragma once

#include "poker/domain/Player.hpp"

namespace poker::domain
{
    /// Test-only gateway to Player's private mutators. In production these are
    /// reachable only by the engine components that Player befriends.
    struct PlayerTestAccess
    {
        static common::Result<void, PlayerError> debit(Player& p, ChipAmount a) { return p.debitChips(a); }
        static void credit(Player& p, ChipAmount a) { p.creditChips(a); }
        static common::Result<void, PlayerError> setHand(Player& p, HandStatus s) { return p.setHandStatus(s); }
        static common::Result<void, PlayerError> setSeat(Player& p, SeatStatus s) { return p.setSeatStatus(s); }
        static Hand& hand(Player& p) { return p.mutableHand(); }
        static void reset(Player& p) { p.resetForNewHand(); }
    };
}
