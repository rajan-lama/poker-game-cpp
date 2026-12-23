#pragma once

#include "GameJournal.hpp"

#include "poker/engine/GameEngine.hpp"

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace poker::web
{
    struct ApiRequest
    {
        std::string method;                          ///< "GET" or "POST".
        std::string path;                            ///< For example "/api/games/ab12/action".
        std::string token;                           ///< The seat token (header X-Player-Token); may be empty.
        std::string body;                            ///< JSON text; may be empty.
        std::map<std::string, std::string> query;    ///< Decoded query parameters.
    };

    struct ApiResponse
    {
        int status = 200;
        std::string body;   ///< Always JSON.
    };

    /// The JSON adapter between a web client and the GameEngine (DECISIONS.md D-24). It formats
    /// engine views and events and passes the client's actions to the engine; it contains no poker
    /// rules. Each seat has an unguessable token, and a request only ever sees that seat's private
    /// cards. It does not touch sockets, so tests call `handle` directly.
    ///
    /// With a save directory, games survive a restart (D-27): each accepted move is journalled and
    /// replayed through the engine by the next WebApi made with the same directory.
    ///
    ///   POST /api/games                  create a game        -> gameId and one token per seat
    ///   GET  /api/games/{id}?since=N     state for the token's seat, plus events after sequence N
    ///                                    with wait=S, the reply is held up to S (max 25) seconds
    ///                                    until there is an event after N (long polling)
    ///   GET  /api/games/{id}/history     finished hands: the seat's visible events, oldest first
    ///   POST /api/games/{id}/start       deal the next hand
    ///   POST /api/games/{id}/action      {"type":"fold|check|call|bet|raise|allin","amount":N}
    ///   POST /api/games/{id}/draw        {"discard":[0,3]}  (positions in the seat's hand, from 0)
    class WebApi
    {
    public:
        struct Options
        {
            std::function<std::uint64_t()> seedSource;   ///< Shuffle seed of each new game.
            std::function<std::string()> tokenSource;    ///< Unguessable ids and tokens.
            std::size_t maxGames = 200;
            bool allowClientSeed = false;   ///< For tests only: whoever picks or learns the seed knows every card.
            std::optional<std::filesystem::path> saveDir;   ///< Where games are saved; none if empty.
            std::size_t maxWaiters = 32;   ///< Held requests at once; past this, a wait is answered at once.
        };

        WebApi();
        explicit WebApi(Options options);

        [[nodiscard]] ApiResponse handle(const ApiRequest& request);

        /// Saved games brought back, and saved files that could not be (they are left untouched).
        [[nodiscard]] std::size_t restoredGames() const { return restored_; }
        [[nodiscard]] const std::vector<std::string>& unreadableGames() const { return unreadable_; }

    private:
        struct Seat
        {
            domain::PlayerId id;
            std::string name;
            std::string token;
        };

        struct LogEntry
        {
            std::size_t seq;
            std::optional<domain::PlayerId> recipient;
            nlohmann::json data;
        };

        struct Game
        {
            engine::GameEngine engine;
            std::vector<Seat> seats;
            std::vector<LogEntry> log;
            std::size_t nextSeq = 1;
            std::string id;
            bool saved = false;   ///< Whether a journal file is being kept.
        };

        ApiResponse createGame(const ApiRequest& request);
        /// Builds a game from the settings; seats get ids and names but no tokens. On failure, the reply.
        [[nodiscard]] std::optional<Game> buildGame(const nlohmann::json& settings, std::uint64_t seed, ApiResponse& error) const;
        void restoreAll();
        [[nodiscard]] bool restore(const GameJournal::Saved& saved);
        void journalMove(Game& game, const Seat& seat, const std::string& op, const std::string& body);
        ApiResponse showGame(Game& game, const ApiRequest& request, std::unique_lock<std::mutex>& lock);
        ApiResponse showHistory(const Game& game, const ApiRequest& request) const;
        ApiResponse startHand(Game& game, const ApiRequest& request);
        ApiResponse act(Game& game, const ApiRequest& request);
        ApiResponse draw(Game& game, const ApiRequest& request);

        void record(Game& game, const engine::GameEngine::Events& events);
        [[nodiscard]] nlohmann::json stateFor(const Game& game, const Seat& seat, std::size_t since) const;
        [[nodiscard]] const Seat* authenticate(const Game& game, const ApiRequest& request) const;

        Options options_;
        std::map<std::string, Game> games_;
        std::mutex mutex_;
        std::condition_variable changed_;   ///< Signalled whenever a game's log grows.
        std::size_t waiters_ = 0;
        std::optional<GameJournal> journal_;
        std::size_t restored_ = 0;
        std::vector<std::string> unreadable_;
    };
}
