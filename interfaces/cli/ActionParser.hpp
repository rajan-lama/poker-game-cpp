#pragma once

#include "poker/engine/PlayerAction.hpp"

#include <string>
#include <string_view>
#include <variant>

namespace poker::cli
{
    /// A typed action. The engine, not the parser, decides whether it is legal.
    struct ParsedAction
    {
        engine::ActionKind action;
    };
    struct HelpRequest {};
    struct QuitRequest {};
    struct ParseError
    {
        std::string message;
    };

    using ParsedCommand = std::variant<ParsedAction, HelpRequest, QuitRequest, ParseError>;

    /// Turns one line of text into a command. Commands (case-insensitive):
    ///   fold | f        check | x        call | c
    ///   bet N | b N     raise N | r N    (N is the total bet level to raise TO)
    ///   allin | a       help | ?         quit | q
    /// This is text handling only; it knows nothing about poker rules.
    [[nodiscard]] ParsedCommand parseCommand(std::string_view line);
}
