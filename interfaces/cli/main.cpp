// Hot-seat command-line poker. All rules run in the engine; this program only reads
// options, builds the game, and starts the terminal interface.

#include "CliApplication.hpp"
#include "CliOptions.hpp"
#include "StdinPlayerInput.hpp"

#include "poker/common/SeededRandomProvider.hpp"

#include <iostream>
#include <memory>
#include <string_view>
#include <vector>

int main(int argc, char** argv)
{
    using namespace poker;

    std::vector<std::string_view> args(argv + 1, argv + argc);
    const auto parsed = cli::parseOptions(args);
    if (!parsed)
    {
        std::cerr << parsed.error() << "\n";
        return 2;
    }
    cli::CliOptions options = parsed.value();
    if (options.help)
    {
        std::cout << cli::usageText();
        return 0;
    }

    auto random = options.seed ? common::SeededRandomProvider(*options.seed) : common::SeededRandomProvider::fromRandomDevice();
    options.seed = random.seed();

    auto engine = engine::GameEngine::create(cli::toConfig(options), cli::toRegistrations(options),
                                             std::make_unique<common::SeededRandomProvider>(random));
    if (!engine)
    {
        std::cerr << "Could not start the game: the settings are not valid (check chips, blinds, and player count).\n";
        return 2;
    }

    std::cout << "Seed: " << *options.seed << "   (rerun with --seed " << *options.seed << " for the same shuffles)\n";
    cli::StdinPlayerInput input(std::cin, std::cout);
    cli::CliApplication app(engine.value(), input, std::cout, options.clearScreen);
    return app.run();
}
