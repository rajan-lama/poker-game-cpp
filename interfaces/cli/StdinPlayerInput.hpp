#pragma once

#include "IPlayerInput.hpp"

#include <iosfwd>

namespace poker::cli
{
    /// Reads from an input stream (stdin in the real program) and writes prompts to an output stream.
    class StdinPlayerInput final : public IPlayerInput
    {
    public:
        StdinPlayerInput(std::istream& in, std::ostream& out) : in_(in), out_(out) {}

        [[nodiscard]] bool confirmHandover(const std::string& playerName) override;
        [[nodiscard]] std::optional<std::string> readCommand(const std::string& prompt) override;
        [[nodiscard]] bool confirmNextHand() override;

    private:
        std::istream& in_;
        std::ostream& out_;
    };
}
