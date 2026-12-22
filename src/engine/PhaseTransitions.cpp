#include "poker/engine/PhaseTransitions.hpp"

#include <algorithm>
#include <array>

namespace poker::engine
{
    namespace
    {
        constexpr std::array<GamePhase, 9> COMMUNITY_CARD_SEQUENCE{
            GamePhase::Starting, GamePhase::Dealing,  GamePhase::PreFlop,
            GamePhase::Flop,     GamePhase::Turn,     GamePhase::River,
            GamePhase::Showdown, GamePhase::Settlement, GamePhase::Completed};

        constexpr std::array<GamePhase, 8> DRAW_SEQUENCE{
            GamePhase::Starting,          GamePhase::Dealing,
            GamePhase::FirstBettingRound, GamePhase::Draw,
            GamePhase::SecondBettingRound, GamePhase::Showdown,
            GamePhase::Settlement,        GamePhase::Completed};
    }

    std::span<const GamePhase> PhaseTransitions::sequence(domain::GameVariant variant) noexcept
    {
        return variant == domain::GameVariant::FiveCardDraw ? std::span<const GamePhase>(DRAW_SEQUENCE)
                                                            : std::span<const GamePhase>(COMMUNITY_CARD_SEQUENCE);
    }

    std::optional<GamePhase> PhaseTransitions::nextPhase(domain::GameVariant variant, GamePhase current) noexcept
    {
        if (current == GamePhase::Waiting || current == GamePhase::Completed)
        {
            return GamePhase::Starting;
        }
        const auto phases = sequence(variant);
        const auto it = std::find(phases.begin(), phases.end(), current);
        if (it == phases.end())
        {
            return std::nullopt;
        }
        return *(it + 1);   // Completed was handled above, so `it` is never the last element.
    }

    bool PhaseTransitions::isBettingPhase(GamePhase phase) noexcept
    {
        switch (phase)
        {
        case GamePhase::PreFlop:
        case GamePhase::Flop:
        case GamePhase::Turn:
        case GamePhase::River:
        case GamePhase::FirstBettingRound:
        case GamePhase::SecondBettingRound:
            return true;
        default:
            return false;
        }
    }

    bool PhaseTransitions::isValidTransition(domain::GameVariant variant, GamePhase from, GamePhase to) noexcept
    {
        if (isBettingPhase(from) && to == GamePhase::Settlement)
        {
            return nextPhase(variant, from).has_value();   // early finish: all but one folded
        }
        const auto next = nextPhase(variant, from);
        return next.has_value() && *next == to;
    }
}
