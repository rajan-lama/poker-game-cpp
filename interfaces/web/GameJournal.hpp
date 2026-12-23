#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace poker::web
{
    /// Saved games on disk (DECISIONS.md D-27): one file per game, one JSON value per line. The first
    /// line describes the game; each later line is one accepted move. The files hold seat tokens and the
    /// shuffle seed, so they are readable by their owner only.
    class GameJournal
    {
    public:
        struct Saved
        {
            std::string id;
            std::vector<nlohmann::json> lines;   ///< Header first. An unfinished last line is left out.
        };

        explicit GameJournal(std::filesystem::path directory);

        /// Starts the file of a new game. False if it could not be written.
        [[nodiscard]] bool create(const std::string& id, const nlohmann::json& header) const;
        /// Adds one move. False if it could not be written.
        [[nodiscard]] bool append(const std::string& id, const nlohmann::json& move) const;
        /// Replaces the file with exactly these lines.
        [[nodiscard]] bool rewrite(const std::string& id, const std::vector<nlohmann::json>& lines) const;
        void remove(const std::string& id) const;
        [[nodiscard]] std::vector<Saved> load() const;

    private:
        [[nodiscard]] std::filesystem::path fileOf(const std::string& id) const;

        std::filesystem::path directory_;
    };
}
