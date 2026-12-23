#pragma once

#include "Api.hpp"
#include "GameJournal.hpp"
#include "IAccounts.hpp"

#include "poker/application/BotPolicyFiles.hpp"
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
    /// The JSON adapter between a web client and the GameEngine (DECISIONS.md D-24). It formats
    /// engine views and events and passes the client's actions to the engine; it contains no poker
    /// rules. Each seat has an unguessable token, and a request only ever sees that seat's private
    /// cards. It does not touch sockets, so tests call `handle` directly.
    ///
    /// With a save directory, games survive a restart (D-27): each accepted move is journalled and
    /// replayed through the engine by the next WebApi made with the same directory.
    ///
    ///   POST /api/games                  create a game        -> gameId and one token per human seat
    ///                                    "bots":N makes the last N names computer players (D-29),
    ///                                    which move inside the request that gives them the turn
    ///   GET  /api/games/{id}?since=N     state for the token's seat, plus events after sequence N
    ///                                    with wait=S, the reply is held up to S (max 25) seconds
    ///                                    until there is an event after N (long polling)
    ///   GET  /api/games/{id}/history     finished hands: the seat's visible events, oldest first
    ///   POST /api/games/{id}/start       deal the next hand
    ///   POST /api/games/{id}/action      {"type":"fold|check|call|bet|raise|allin","amount":N}
    ///   POST /api/games/{id}/draw        {"discard":[0,3]}  (positions in the seat's hand, from 0)
    /// With accounts (D-31), every game request needs a login, the first seat a user opens in a game
    /// is linked to them, and each finished hand is recorded for the linked users. Without, anyone plays.
    class WebApi
    {
    public:
        struct Options
        {
            std::function<std::uint64_t()> seedSource;   ///< Shuffle seed of each new game.
            std::function<std::string()> tokenSource;    ///< Unguessable ids and tokens.
            std::size_t maxGames = 200;
            IAccounts* accounts = nullptr;   ///< Not owned; must outlive the WebApi. None: no logins.
            application::BotPolicies botPolicies;   ///< Trained computer players by variant; rules for the others.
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
            bool bot = false;   ///< Played by the server; its token is never sent to anyone.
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
            std::map<std::uint32_t, UserId> users = {};               ///< Seats linked to accounts.
            std::map<std::uint32_t, std::int64_t> chipsAtStart = {};  ///< Stacks before the current hand.
        };

        ApiResponse createGame(const ApiRequest& request);
        /// Builds a game from the settings; seats get ids and names but no tokens. On failure, the reply.
        [[nodiscard]] std::optional<Game> buildGame(const nlohmann::json& settings, std::uint64_t seed, ApiResponse& error) const;
        void restoreAll();
        [[nodiscard]] bool restore(const GameJournal::Saved& saved);
        void runBots(Game& game);
        void linkUser(Game& game, const Seat& seat, UserId user);
        void recordResults(Game& game);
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
        bool replaying_ = false;   ///< Saved moves are being replayed, so bots must not add their own.
        std::vector<std::string> unreadable_;
    };
}
