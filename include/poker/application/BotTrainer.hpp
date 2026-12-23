#pragma once

#include "poker/application/BotPolicy.hpp"

#include <cstddef>
#include <cstdint>

namespace poker::application
{
    /// Learns a policy by playing this many hands against itself and the rule-based bot.
    /// The same arguments give the same policy.
    [[nodiscard]] BotPolicy trainPolicy(domain::GameVariant variant, std::size_t hands, std::uint64_t seed);

    struct Evaluation
    {
        std::size_t hands = 0;
        double bigBlindsPer100 = 0.0;   ///< Average winnings of the learned player per 100 hands.
        double margin = 0.0;            ///< 95% confidence half-width of that average.
    };

    /// Seats one learned player against rule-based bots.
    [[nodiscard]] Evaluation evaluatePolicy(const BotPolicy& policy, domain::GameVariant variant, std::size_t hands,
                                            std::uint64_t seed);
}
