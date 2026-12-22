#include "StdinPlayerInput.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>

namespace poker::cli
{
    namespace
    {
        bool isQuit(const std::string& line)
        {
            std::string trimmed = line;
            trimmed.erase(std::remove_if(trimmed.begin(), trimmed.end(), [](unsigned char c) { return std::isspace(c); }),
                          trimmed.end());
            std::transform(trimmed.begin(), trimmed.end(), trimmed.begin(), [](unsigned char c) { return std::tolower(c); });
            return trimmed == "q" || trimmed == "quit";
        }
    }

    bool StdinPlayerInput::confirmHandover(const std::string& playerName)
    {
        out_ << "Press Enter when " << playerName << " is ready (q to quit): " << std::flush;
        std::string line;
        return std::getline(in_, line) && !isQuit(line);
    }

    std::optional<std::string> StdinPlayerInput::readCommand(const std::string& prompt)
    {
        out_ << prompt << std::flush;
        std::string line;
        if (!std::getline(in_, line)) { return std::nullopt; }
        return line;
    }

    bool StdinPlayerInput::confirmNextHand()
    {
        out_ << "Press Enter for the next hand (q to quit): " << std::flush;
        std::string line;
        return std::getline(in_, line) && !isQuit(line);
    }
}
