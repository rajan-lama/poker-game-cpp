#include "GameJournal.hpp"

#include <algorithm>
#include <fstream>
#include <system_error>

namespace poker::web
{
    namespace fs = std::filesystem;

    GameJournal::GameJournal(fs::path directory) : directory_(std::move(directory))
    {
        std::error_code error;
        // Only a directory made here is restricted; an existing one keeps the permissions its owner chose.
        if (fs::create_directories(directory_, error))
        {
            fs::permissions(directory_, fs::perms::owner_all, error);
        }
    }

    fs::path GameJournal::fileOf(const std::string& id) const { return directory_ / (id + ".jsonl"); }

    bool GameJournal::create(const std::string& id, const nlohmann::json& header) const { return rewrite(id, {header}); }

    bool GameJournal::append(const std::string& id, const nlohmann::json& move) const
    {
        std::ofstream out(fileOf(id), std::ios::app | std::ios::binary);
        out << move.dump() << '\n' << std::flush;
        return static_cast<bool>(out);
    }

    bool GameJournal::rewrite(const std::string& id, const std::vector<nlohmann::json>& lines) const
    {
        // Written beside the target and renamed over it, so a crash leaves the old file or the new one.
        const fs::path target = fileOf(id);
        fs::path temporary = target;
        temporary += ".tmp";
        std::error_code error;
        {
            const std::ofstream empty(temporary, std::ios::trunc);
            if (!empty) { return false; }
        }
        // Restrict the file before any secret goes into it.
        fs::permissions(temporary, fs::perms::owner_read | fs::perms::owner_write, error);
        if (error) { return false; }
        {
            std::ofstream out(temporary, std::ios::trunc | std::ios::binary);
            for (const auto& line : lines) { out << line.dump() << '\n'; }
            out.flush();
            if (!out) { return false; }
        }
        fs::rename(temporary, target, error);
        return !error;
    }

    void GameJournal::remove(const std::string& id) const
    {
        std::error_code error;
        fs::remove(fileOf(id), error);
    }

    std::vector<GameJournal::Saved> GameJournal::load() const
    {
        std::vector<Saved> games;
        std::error_code error;
        for (const auto& entry : fs::directory_iterator(directory_, error))
        {
            if (entry.path().extension() != ".jsonl") { continue; }
            Saved saved;
            saved.id = entry.path().stem().string();
            std::ifstream in(entry.path(), std::ios::binary);
            std::string text;
            while (std::getline(in, text))
            {
                if (in.eof()) { break; }   // no newline: the write was cut off
                auto line = nlohmann::json::parse(text, nullptr, false);
                if (line.is_discarded()) { break; }
                saved.lines.push_back(std::move(line));
            }
            games.push_back(std::move(saved));
        }
        std::sort(games.begin(), games.end(), [](const Saved& a, const Saved& b) { return a.id < b.id; });
        return games;
    }
}
