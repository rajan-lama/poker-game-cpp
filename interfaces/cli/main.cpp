// Throwaway demo of the Phase 1 building blocks (Deck, Hand, SeededRandomProvider).
// It deals a Texas Hold'em layout and prints it. There is no betting, hand ranking
// or winner yet. It deliberately shows EVERY player's cards to demonstrate that a
// seed reproduces a deal; the real game must never do this (AGENTS.md §9.4).

#include "poker/common/SeededRandomProvider.hpp"
#include "poker/domain/Deck.hpp"
#include "poker/domain/GameConfig.hpp"
#include "poker/domain/Hand.hpp"

#include <charconv>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    using poker::common::SeededRandomProvider;
    using poker::domain::Card;
    using poker::domain::Deck;
    using poker::domain::GameConfig;
    using poker::domain::Hand;

    constexpr std::size_t DEFAULT_PLAYERS = 4;

    struct Options
    {
        std::optional<std::uint64_t> seed;
        std::size_t players = DEFAULT_PLAYERS;
        bool help = false;
    };

    void printUsage(std::ostream& out)
    {
        out << "Usage: poker_cli [--seed N] [--players 2-9]\n"
               "  --seed N      Reproducible deal (omit for a random seed, which is printed).\n"
               "  --players N   Number of players, 2 to 9 (default " << DEFAULT_PLAYERS << ").\n"
               "  --help        Show this help.\n";
    }

    template <typename T>
    std::optional<T> parseNumber(std::string_view text)
    {
        T value{};
        const auto* end = text.data() + text.size();
        const auto [ptr, ec] = std::from_chars(text.data(), end, value);
        if (text.empty() || ec != std::errc{} || ptr != end)
        {
            return std::nullopt;
        }
        return value;
    }

    /// Returns an error message on invalid arguments.
    std::optional<std::string> parseArguments(int argc, char** argv, Options& options)
    {
        for (int i = 1; i < argc; ++i)
        {
            const std::string_view arg = argv[i];
            if (arg == "--help" || arg == "-h")
            {
                options.help = true;
            }
            else if (arg == "--seed" || arg == "--players")
            {
                if (i + 1 >= argc)
                {
                    return std::string(arg) + " requires a value";
                }
                const std::string_view value = argv[++i];
                if (arg == "--seed")
                {
                    const auto seed = parseNumber<std::uint64_t>(value);
                    if (!seed)
                    {
                        return "invalid seed '" + std::string(value) + "' (expected a non-negative integer)";
                    }
                    options.seed = *seed;
                }
                else
                {
                    const auto players = parseNumber<std::size_t>(value);
                    if (!players || *players < GameConfig::MIN_PLAYERS || *players > GameConfig::MAX_PLAYERS)
                    {
                        return "invalid player count '" + std::string(value) + "' (expected 2 to 9)";
                    }
                    options.players = *players;
                }
            }
            else
            {
                return "unknown argument '" + std::string(arg) + "'";
            }
        }
        return std::nullopt;
    }

    std::string describe(const Hand& hand)
    {
        std::string text;
        for (const Card& card : hand.getCards())
        {
            text += (text.empty() ? "" : " ") + card.toString();
        }
        return text;
    }

    /// Draws one card; stops the demo if the deck is unexpectedly empty.
    bool draw(Deck& deck, Hand& destination)
    {
        const auto card = deck.drawCard();
        if (!card || !destination.addCard(card.value()))
        {
            std::cerr << "error: could not deal a card\n";
            return false;
        }
        return true;
    }

    bool burn(Deck& deck)
    {
        if (!deck.drawCard())
        {
            std::cerr << "error: could not burn a card\n";
            return false;
        }
        return true;
    }
}

int main(int argc, char** argv)
{
    Options options;
    if (const auto error = parseArguments(argc, argv, options))
    {
        std::cerr << "error: " << *error << "\n\n";
        printUsage(std::cerr);
        return 2;
    }
    if (options.help)
    {
        printUsage(std::cout);
        return 0;
    }

    auto random = options.seed ? SeededRandomProvider(*options.seed) : SeededRandomProvider::fromRandomDevice();

    Deck deck;
    deck.shuffle(random);

    std::vector<Hand> holeCards(options.players, Hand(2));
    Hand board(5);

    // Two rounds, one card at a time, as at a real table.
    for (int round = 0; round < 2; ++round)
    {
        for (Hand& hand : holeCards)
        {
            if (!draw(deck, hand)) { return 1; }
        }
    }
    // Burn one card before the flop, the turn, and the river (GAME_RULES.md §10.2).
    if (!burn(deck)) { return 1; }
    for (int i = 0; i < 3; ++i) { if (!draw(deck, board)) { return 1; } }
    if (!burn(deck) || !draw(deck, board)) { return 1; }
    if (!burn(deck) || !draw(deck, board)) { return 1; }

    std::cout << "Poker Game Engine - deal demo (no betting or winner yet)\n"
              << "Seed: " << random.seed() << "   (rerun with --seed " << random.seed() << " for the same deal)\n\n";
    for (std::size_t i = 0; i < holeCards.size(); ++i)
    {
        std::cout << "Player " << (i + 1) << ": " << describe(holeCards[i]) << '\n';
    }
    std::cout << "\nBoard:    " << describe(board) << '\n'
              << "Cards left in deck: " << deck.remainingCards() << '\n';
    return 0;
}
