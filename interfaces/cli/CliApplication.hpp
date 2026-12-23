#pragma once

#include "ActionParser.hpp"
#include "CliRenderer.hpp"
#include "IPlayerInput.hpp"

#include "poker/application/BotPolicy.hpp"

#include "poker/engine/GameEngine.hpp"

#include <iosfwd>
#include <optional>
#include <set>

namespace poker::cli
{
    /// Runs a hot-seat game in a terminal on top of a GameEngine.
    ///
    /// Privacy (DECISIONS.md D-10): whenever the player to act changes, the screen is
    /// cleared and only "pass the device to X" is shown. The player's own cards appear
    /// only after they confirm, and no other player's cards are ever printed before showdown.
    /// All rules live in the engine: this class prints, reads, and forwards actions.
    class CliApplication
    {
    public:
        CliApplication(engine::GameEngine& engine, IPlayerInput& input, std::ostream& out, bool clearScreen,
                       std::set<domain::PlayerId> bots = {},
                       std::optional<application::BotPolicy> policy = std::nullopt);

        /// Plays hands until the session ends or a player quits. Returns 0.
        int run();

    private:
        /// Plays one hand. False if the players asked to quit.
        [[nodiscard]] bool playHand();
        [[nodiscard]] bool takeTurn(domain::PlayerId actor);
        [[nodiscard]] bool takeBotTurn(domain::PlayerId actor);
        [[nodiscard]] bool humansRemain() const;
        void clear();
        void showHandResult();
        /// Narrates public events for the next screen and keeps them as part of the current hand's history.
        void remember(const engine::GameEngine::Events& events);
        void showHistory(const HistoryRequest& request);

        engine::GameEngine& engine_;
        IPlayerInput& input_;
        std::ostream& out_;
        bool clearScreen_;
        CliRenderer renderer_;
        std::vector<std::string> recent_;            ///< Public events since the last screen.
        std::set<domain::PlayerId> bots_;            ///< Seats played by the computer.
        std::size_t humans_ = 0;
        std::optional<application::BotPolicy> policy_;
        std::optional<domain::PlayerId> lastViewer_;  ///< Who last had the device.
        std::vector<std::vector<std::string>> history_;  ///< Public lines of each hand, hand 1 first.
    };
}
