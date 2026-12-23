#include "ActionParser.hpp"

#include "poker/domain/ChipAmount.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <vector>

namespace poker::cli
{
    namespace
    {
        std::vector<std::string> tokenize(std::string_view line)
        {
            std::vector<std::string> tokens;
            std::string current;
            for (const char raw : line)
            {
                const auto c = static_cast<unsigned char>(raw);
                if (std::isspace(c))
                {
                    if (!current.empty()) { tokens.push_back(std::move(current)); current.clear(); }
                }
                else
                {
                    current.push_back(static_cast<char>(std::tolower(c)));
                }
            }
            if (!current.empty()) { tokens.push_back(std::move(current)); }
            return tokens;
        }

        /// Digits only: no sign, no decimals, no trailing text.
        ParsedCommand parseAmount(const std::string& word, const std::string& text, bool isRaise)
        {
            std::int64_t value = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            const bool digitsOnly = std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c); });
            if (!digitsOnly || error != std::errc{} || end != text.data() + text.size() || value <= 0)
            {
                return ParseError{"'" + text + "' is not a valid amount; use a whole number above zero, e.g. '" + word + " 50'."};
            }
            if (isRaise) { return ParsedAction{engine::Raise{domain::ChipAmount(value)}}; }
            return ParsedAction{engine::Bet{domain::ChipAmount(value)}};
        }
    }

    ParsedCommand parseCommand(std::string_view line)
    {
        const auto tokens = tokenize(line);
        if (tokens.empty()) { return ParseError{"Type a command, or 'help' to see the options."}; }

        const std::string& word = tokens[0];
        const auto noArgument = [&](ParsedCommand ok) -> ParsedCommand
        {
            if (tokens.size() != 1) { return ParseError{"'" + word + "' takes no amount."}; }
            return ok;
        };

        if (word == "fold" || word == "f") { return noArgument(ParsedAction{engine::Fold{}}); }
        if (word == "check" || word == "x") { return noArgument(ParsedAction{engine::Check{}}); }
        if (word == "call" || word == "c") { return noArgument(ParsedAction{engine::Call{}}); }
        if (word == "allin" || word == "all-in" || word == "a") { return noArgument(ParsedAction{engine::AllIn{}}); }
        if (word == "help" || word == "?" || word == "h") { return noArgument(HelpRequest{}); }
        if (word == "quit" || word == "q") { return noArgument(QuitRequest{}); }

        if (word == "history")
        {
            if (tokens.size() == 1) { return HistoryRequest{}; }
            std::size_t hand = 0;
            const std::string& text = tokens[1];
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), hand);
            if (tokens.size() != 2 || error != std::errc{} || end != text.data() + text.size() || hand == 0)
            {
                return ParseError{"Use 'history' for this hand, or 'history 2' for hand 2."};
            }
            return HistoryRequest{hand};
        }

        if (word == "stand" || word == "s" || word == "pat") { return noArgument(ParsedDraw{}); }
        if (word == "draw" || word == "d")
        {
            if (tokens.size() == 1) { return ParseError{"'draw' needs the card positions to exchange, e.g. 'draw 1 3'. Use 'stand' to keep your hand."}; }
            ParsedDraw draw;
            for (std::size_t i = 1; i < tokens.size(); ++i)
            {
                const std::string& text = tokens[i];
                std::size_t value = 0;
                const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
                const bool digitsOnly = std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c); });
                if (!digitsOnly || error != std::errc{} || end != text.data() + text.size() || value == 0)
                {
                    return ParseError{"'" + text + "' is not a card position; use the numbers shown next to your cards, e.g. 'draw 1 3'."};
                }
                draw.positions.push_back(value);
            }
            return draw;
        }

        if (word == "bet" || word == "b" || word == "raise" || word == "r")
        {
            const bool isRaise = word[0] == 'r';
            const std::string full = isRaise ? "raise" : "bet";
            if (tokens.size() != 2) { return ParseError{"'" + full + "' needs one amount, e.g. '" + full + " 50'."}; }
            return parseAmount(full, tokens[1], isRaise);
        }
        return ParseError{"Unknown command '" + word + "'. Type 'help' to see the options."};
    }
}
