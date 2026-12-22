#pragma once

#include "poker/domain/GameConfig.hpp"
#include "poker/engine/GameEngine.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace poker::cli
{
    struct CliOptions
    {
        std::size_t players = 4;
        std::optional<std::uint64_t> seed;
        std::int64_t startingChips = 1000;
        std::int64_t smallBlind = 5;
        std::int64_t bigBlind = 10;
        std::int64_t ante = 0;
        domain::GameVariant variant = domain::GameVariant::TexasHoldem;
        domain::BettingStructure structure = domain::BettingStructure::NoLimit;
        std::vector<std::string> names;   ///< Empty means "Player 1", "Player 2", ...
        bool clearScreen = true;
        bool help = false;
    };

    /// Parses command-line arguments (without the program name). On failure the
    /// message says what to fix.
    [[nodiscard]] common::Result<CliOptions, std::string> parseOptions(const std::vector<std::string_view>& args);

    [[nodiscard]] std::string usageText();

    /// The engine configuration the options describe. The engine still validates it.
    [[nodiscard]] domain::GameConfig toConfig(const CliOptions& options);

    [[nodiscard]] std::vector<engine::PlayerRegistration> toRegistrations(const CliOptions& options);
}
