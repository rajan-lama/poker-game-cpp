// Trains computer players by self-play and reports how they do against the rule-based bot (D-30).

#include "poker/application/BotTrainer.hpp"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>

int main(int argc, char** argv)
{
    using namespace poker;
    std::size_t hands = 2'000'000;
    std::uint64_t seed = 1;
    std::filesystem::path out = "bot-policies";

    for (int i = 1; i < argc; i += 2)
    {
        const std::string arg = argv[i];
        const std::string value = i + 1 < argc ? argv[i + 1] : "";
        std::uint64_t number = 0;
        const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), number);
        const bool numeric = !value.empty() && error == std::errc{} && end == value.data() + value.size();
        if (arg == "--hands" && numeric) { hands = number; }
        else if (arg == "--seed" && numeric) { seed = number; }
        else if (arg == "--out" && !value.empty()) { out = value; }
        else
        {
            std::cerr << "Usage: poker_train [--hands N] [--seed N] [--out DIR]\n"
                         "Trains one computer player per variant and writes DIR/<variant>.policy.\n";
            return arg == "--help" ? 0 : 2;
        }
    }

    std::filesystem::create_directories(out);
    const std::pair<domain::GameVariant, const char*> variants[] = {{domain::GameVariant::TexasHoldem, "holdem"},
                                                                    {domain::GameVariant::Omaha, "omaha"},
                                                                    {domain::GameVariant::FiveCardDraw, "draw"}};
    for (const auto& [variant, name] : variants)
    {
        std::cout << name << ": training on " << hands << " hands..." << std::endl;
        const auto policy = application::trainPolicy(variant, hands, seed);
        std::ofstream file(out / (std::string(name) + ".policy"));
        policy.save(file, variant);
        if (!file) { std::cerr << "Could not write to " << out.string() << "\n"; return 1; }
        const auto result = application::evaluatePolicy(policy, variant, 100'000, seed + 1'000'000);
        std::cout << name << ": " << result.bigBlindsPer100 << " +/- " << result.margin
                  << " big blinds per 100 hands against the rule-based bot (" << result.hands << " hands)" << std::endl;
    }
    return 0;
}
