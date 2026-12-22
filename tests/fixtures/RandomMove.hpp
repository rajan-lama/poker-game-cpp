#pragma once

#include "poker/common/SeededRandomProvider.hpp"
#include "poker/engine/BettingEngine.hpp"
#include "poker/engine/PlayerAction.hpp"

#include <cstddef>
#include <vector>

namespace poker::testing
{
    /// Picks a random move that `legal` allows. Check and call are weighted up so hands reach later streets.
    inline engine::ActionKind chooseRandomMove(const engine::LegalActions& legal, common::SeededRandomProvider& random)
    {
        using domain::ChipAmount;
        std::vector<engine::ActionKind> moves;
        if (legal.canFold) { moves.push_back(engine::Fold{}); }
        if (legal.canCheck) { moves.push_back(engine::Check{}); moves.push_back(engine::Check{}); }
        if (legal.canCall) { moves.push_back(engine::Call{}); moves.push_back(engine::Call{}); }
        const auto pick = [&](std::int64_t lo, std::int64_t hi)
        {
            return lo + static_cast<std::int64_t>(random.nextBelow(static_cast<std::size_t>(hi - lo + 1)));
        };
        if (legal.canBet)
        {
            moves.push_back(engine::Bet{legal.minBet});
            moves.push_back(engine::Bet{legal.maxBet});
            moves.push_back(engine::Bet{ChipAmount(pick(legal.minBet.value(), legal.maxBet.value()))});
        }
        if (legal.canRaise)
        {
            moves.push_back(engine::Raise{legal.minRaiseTo});
            moves.push_back(engine::Raise{legal.maxRaiseTo});
            moves.push_back(engine::Raise{ChipAmount(pick(legal.minRaiseTo.value(), legal.maxRaiseTo.value()))});
        }
        if (legal.canAllIn) { moves.push_back(engine::AllIn{}); }
        return moves[random.nextBelow(moves.size())];
    }
}
