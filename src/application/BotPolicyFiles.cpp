#include "poker/application/BotPolicyFiles.hpp"

#include <fstream>
#include <utility>

namespace poker::application
{
    BotPolicies loadBotPolicies(const std::filesystem::path& directory)
    {
        using domain::GameVariant;
        BotPolicies policies;
        for (const auto& [variant, name] : {std::pair{GameVariant::TexasHoldem, "holdem.policy"},
                                            std::pair{GameVariant::Omaha, "omaha.policy"},
                                            std::pair{GameVariant::FiveCardDraw, "draw.policy"}})
        {
            std::ifstream in(directory / name);
            if (auto policy = BotPolicy::load(in, variant)) { policies.emplace(variant, *policy); }
        }
        return policies;
    }
}
