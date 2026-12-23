#pragma once

#include "poker/application/BotPolicy.hpp"

#include <filesystem>
#include <map>

namespace poker::application
{
    using BotPolicies = std::map<domain::GameVariant, BotPolicy>;

    /// Reads holdem.policy, omaha.policy and draw.policy from a directory, as poker_train writes them.
    /// A variant with a missing or unreadable file is left out.
    [[nodiscard]] BotPolicies loadBotPolicies(const std::filesystem::path& directory);
}
