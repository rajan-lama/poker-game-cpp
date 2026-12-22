#pragma once

#include <cstdint>
#include <string_view>

namespace poker::engine
{
    /// Phases of a hand. Which phases occur, and in what order, depends on the
    /// variant (see PhaseTransitions). Pausing is not part of the MVP.
    enum class GamePhase : std::uint8_t
    {
        Waiting,
        Starting,
        Dealing,
        PreFlop,
        Flop,
        Turn,
        River,
        FirstBettingRound,   // Five-Card Draw
        Draw,                // Five-Card Draw
        SecondBettingRound,  // Five-Card Draw
        Showdown,
        Settlement,
        Completed
    };

    [[nodiscard]] constexpr std::string_view phaseName(GamePhase phase) noexcept
    {
        switch (phase)
        {
        case GamePhase::Waiting:            return "Waiting";
        case GamePhase::Starting:           return "Starting";
        case GamePhase::Dealing:            return "Dealing";
        case GamePhase::PreFlop:            return "Pre-Flop";
        case GamePhase::Flop:               return "Flop";
        case GamePhase::Turn:               return "Turn";
        case GamePhase::River:              return "River";
        case GamePhase::FirstBettingRound:  return "First Betting Round";
        case GamePhase::Draw:               return "Draw";
        case GamePhase::SecondBettingRound: return "Second Betting Round";
        case GamePhase::Showdown:           return "Showdown";
        case GamePhase::Settlement:         return "Settlement";
        case GamePhase::Completed:          return "Completed";
        }
        return "Unknown";
    }
}
