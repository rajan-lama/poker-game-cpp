#pragma once

#include <optional>
#include <string>

namespace poker::cli
{
    /// Where the CLI gets its human input. The terminal implementation reads stdin;
    /// tests supply scripted implementations.
    class IPlayerInput
    {
    public:
        virtual ~IPlayerInput() = default;

        /// Blocks until the named player confirms they hold the device.
        /// Returns false if the session should end (quit or end of input).
        [[nodiscard]] virtual bool confirmHandover(const std::string& playerName) = 0;

        /// Reads one command line for the player at the device. Empty at end of input.
        [[nodiscard]] virtual std::optional<std::string> readCommand(const std::string& prompt) = 0;

        /// Asks whether to deal another hand. False means stop.
        [[nodiscard]] virtual bool confirmNextHand() = 0;
    };
}
