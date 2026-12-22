#pragma once

#include "poker/engine/PlayerAction.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace poker::cli
{
    /// A typed action. The engine, not the parser, decides whether it is legal.
    struct ParsedAction
    {
        engine::ActionKind action;
    };
    /// Cards to exchange in Five-Card Draw, as 1-based positions in the player's hand as displayed.
    /// Empty means standing pat. The parser checks only that they are digits; the application maps
    /// them to cards and the engine validates the exchange.
    struct ParsedDraw
    {
        std::vector<std::size_t> positions;
    };
    struct HelpRequest {};
    struct QuitRequest {};
    struct ParseError
    {
        std::string message;
    };

    using ParsedCommand = std::variant<ParsedAction, ParsedDraw, HelpRequest, QuitRequest, ParseError>;

    /// Turns one line of text into a command. Commands (case-insensitive):
    ///   fold | f        check | x        call | c
    ///   bet N | b N     raise N | r N    (N is the total bet level to raise TO)
    ///   allin | a       help | ?         quit | q
    ///   draw 1 3 5 | d 1 3 5   exchange the cards in those positions (Five-Card Draw)
    ///   stand | s | pat        keep all five cards
    /// This is text handling only; it knows nothing about poker rules.
    [[nodiscard]] ParsedCommand parseCommand(std::string_view line);
}
