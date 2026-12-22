#pragma once

#include "poker/engine/ActionError.hpp"
#include "poker/engine/DrawError.hpp"
#include "poker/engine/GameEngine.hpp"
#include "poker/engine/GameEvent.hpp"
#include "poker/engine/GameView.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace poker::cli
{
    /// Turns engine views and events into text. It formats what the engine reports and
    /// decides nothing about the game. Only public information is formatted by the
    /// table and narration functions; `privateSection` is the only one that prints hole cards.
    class CliRenderer
    {
    public:
        /// Remembers each player's display name from the initial view.
        explicit CliRenderer(const engine::PublicGameView& initialView);

        [[nodiscard]] const std::string& nameOf(domain::PlayerId id) const;

        /// The public table: street, board, pot, bets, and one row per player. No private cards.
        [[nodiscard]] std::string tableScreen(const engine::PublicGameView& view) const;

        /// The viewer's own hole cards and their legal actions.
        [[nodiscard]] std::string privateSection(const engine::PlayerGameView& view) const;

        /// Public events as readable lines. Private events (hole cards) produce nothing.
        [[nodiscard]] std::vector<std::string> narrate(const engine::GameEngine::Events& events) const;

        /// Final chip counts.
        [[nodiscard]] std::string standings(const engine::PublicGameView& view) const;

        [[nodiscard]] static std::string describe(engine::ActionError error);
        [[nodiscard]] static std::string describe(engine::DrawError error);
        [[nodiscard]] static std::string commandHelp();

    private:
        std::unordered_map<std::uint32_t, std::string> names_;
    };
}
