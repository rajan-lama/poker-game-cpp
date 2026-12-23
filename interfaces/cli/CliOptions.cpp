#include "CliOptions.hpp"

#include <algorithm>
#include <charconv>
#include <sstream>

namespace poker::cli
{
    namespace
    {
        using Err = std::string;

        template <typename T>
        std::optional<T> parseNumber(std::string_view text)
        {
            T value{};
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (error != std::errc{} || end != text.data() + text.size()) { return std::nullopt; }
            return value;
        }

        std::vector<std::string> splitNames(std::string_view text)
        {
            std::vector<std::string> out;
            std::string current;
            for (const char c : text)
            {
                if (c == ',') { out.push_back(current); current.clear(); }
                else { current.push_back(c); }
            }
            out.push_back(current);
            return out;
        }
    }

    std::string usageText()
    {
        return "Usage: poker_cli [options]\n"
               "  --players N          Number of players, 2 to 9 (default 4).\n"
               "  --names A,B,C        Player names, comma separated (also sets the player count).\n"
               "  --bots N             Make the last N players computer players; at least one stays human (default 0).\n"
               "  --bot-policy DIR     Use computer players trained by poker_train.\n"
               "  --seed N             Reproducible shuffles (omit for a random seed, which is printed).\n"
               "  --chips N            Starting chips per player (default 1000).\n"
               "  --small-blind N      Small blind (default 5).\n"
               "  --big-blind N        Big blind (default 10).\n"
               "  --ante N             Ante per player (default 0; 5 for draw).\n"
               "  --variant V          holdem (default), omaha or draw (Five-Card Draw).\n"
               "  --structure S        nolimit, potlimit or fixedlimit (default: nolimit for holdem, potlimit for omaha,\n"
               "                       fixedlimit for draw, which supports nothing else).\n"
               "  --no-clear           Do not clear the screen (for logs and testing only: it gives up hot-seat privacy).\n"
               "  --help               Show this text.\n";
    }

    common::Result<CliOptions, std::string> parseOptions(const std::vector<std::string_view>& args)
    {
        using R = common::Result<CliOptions, Err>;
        CliOptions options;
        bool playersGiven = false;

        for (std::size_t i = 0; i < args.size(); ++i)
        {
            const std::string_view arg = args[i];
            if (arg == "--help" || arg == "-h") { options.help = true; continue; }
            if (arg == "--no-clear") { options.clearScreen = false; continue; }

            const bool known = arg == "--players" || arg == "--names" || arg == "--seed" || arg == "--chips" ||
                               arg == "--small-blind" || arg == "--big-blind" || arg == "--ante" ||
                               arg == "--variant" || arg == "--structure" || arg == "--bots" || arg == "--bot-policy";
            if (!known) { return R::failure("Unknown option '" + std::string(arg) + "'.\n\n" + usageText()); }
            if (i + 1 >= args.size()) { return R::failure("Option '" + std::string(arg) + "' needs a value."); }
            const std::string_view value = args[++i];
            const auto bad = [&] { return R::failure("Invalid value '" + std::string(value) + "' for " + std::string(arg) + "."); };

            if (arg == "--players")
            {
                const auto n = parseNumber<std::size_t>(value);
                if (!n || *n < domain::GameConfig::MIN_PLAYERS || *n > domain::GameConfig::MAX_PLAYERS)
                {
                    return R::failure("--players must be a number from 2 to 9.");
                }
                options.players = *n;
                playersGiven = true;
            }
            else if (arg == "--names")
            {
                options.names = splitNames(value);
                for (const auto& name : options.names)
                {
                    if (name.empty()) { return R::failure("--names cannot contain an empty name."); }
                }
            }
            else if (arg == "--bots")
            {
                const auto n = parseNumber<std::size_t>(value);
                if (!n) { return bad(); }
                options.bots = *n;
            }
            else if (arg == "--bot-policy") { options.botPolicyDir = value; }
            else if (arg == "--seed")
            {
                const auto n = parseNumber<std::uint64_t>(value);
                if (!n) { return bad(); }
                options.seed = *n;
            }
            else if (arg == "--variant")
            {
                if (value == "holdem") { options.variant = domain::GameVariant::TexasHoldem; }
                else if (value == "omaha") { options.variant = domain::GameVariant::Omaha; }
                else if (value == "draw") { options.variant = domain::GameVariant::FiveCardDraw; }
                else { return R::failure("--variant must be 'holdem', 'omaha' or 'draw'."); }
            }
            else if (arg == "--structure")
            {
                if (value == "nolimit") { options.structure = domain::BettingStructure::NoLimit; }
                else if (value == "potlimit") { options.structure = domain::BettingStructure::PotLimit; }
                else if (value == "fixedlimit") { options.structure = domain::BettingStructure::FixedLimit; }
                else { return R::failure("--structure must be 'nolimit', 'potlimit' or 'fixedlimit'."); }
            }
            else
            {
                const auto n = parseNumber<std::int64_t>(value);
                if (!n || *n < 0) { return bad(); }
                if (arg == "--chips") { options.startingChips = *n; }
                else if (arg == "--small-blind") { options.smallBlind = *n; }
                else if (arg == "--big-blind") { options.bigBlind = *n; }
                else { options.ante = *n; }
            }
        }

        if (!options.names.empty())
        {
            if (playersGiven && options.names.size() != options.players)
            {
                return R::failure("--names lists " + std::to_string(options.names.size()) + " names but --players is " +
                                  std::to_string(options.players) + ".");
            }
            options.players = options.names.size();
            if (options.players < domain::GameConfig::MIN_PLAYERS || options.players > domain::GameConfig::MAX_PLAYERS)
            {
                return R::failure("Between 2 and 9 names are needed.");
            }
        }
        if (options.bots >= options.players)
        {
            return R::failure("--bots must be fewer than the number of players: at least one player is human.");
        }
        return R::success(std::move(options));
    }

    domain::GameConfig toConfig(const CliOptions& options)
    {
        domain::GameConfig config = domain::GameConfig::defaultsFor(options.variant);
        if (options.structure) { config.bettingStructure = *options.structure; }
        config.startingChips = domain::ChipAmount(options.startingChips);
        config.smallBlind = domain::ChipAmount(options.smallBlind);
        config.bigBlind = domain::ChipAmount(options.bigBlind);
        if (options.ante) { config.ante = domain::ChipAmount(*options.ante); }
        config.randomSeed = options.seed;
        return config;
    }

    std::vector<engine::PlayerRegistration> toRegistrations(const CliOptions& options)
    {
        std::vector<engine::PlayerRegistration> out;
        for (std::size_t i = 0; i < options.players; ++i)
        {
            std::string name = i < options.names.size() ? options.names[i] : "Player " + std::to_string(i + 1);
            out.push_back({domain::PlayerId(static_cast<std::uint32_t>(i + 1)), std::move(name)});
        }
        return out;
    }
}
