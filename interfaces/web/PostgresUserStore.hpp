#pragma once

#include "IUserStore.hpp"

#include <memory>
#include <string>

struct pg_conn;

namespace poker::web
{
    /// IUserStore in PostgreSQL. It creates its tables if they are missing. Sessions last 30 days.
    /// Every value is sent as a query parameter. Not thread-safe: AccountService serialises calls.
    class PostgresUserStore final : public IUserStore
    {
    public:
        /// `connection` is a libpq connection string, for example "dbname=poker_dev".
        /// Throws std::runtime_error if the database cannot be reached or prepared.
        explicit PostgresUserStore(const std::string& connection);

        std::optional<UserId> createUser(const std::string& name, const std::string& passwordHash) override;
        std::optional<StoredUser> findUser(const std::string& name) override;
        std::optional<StoredUser> userForSession(const std::string& sessionHash) override;
        void addSession(const std::string& sessionHash, UserId user) override;
        void removeSession(const std::string& sessionHash) override;
        void claimSeat(const std::string& gameId, std::uint32_t seat, UserId user) override;
        std::map<std::uint32_t, UserId> seatsOf(const std::string& gameId) override;
        void recordHand(UserId user, const HandRecord& record) override;
        UserStats statsOf(UserId user) override;

    private:
        using Rows = std::vector<std::vector<std::string>>;
        Rows run(const char* sql, const std::vector<std::string>& values = {});

        std::unique_ptr<pg_conn, void (*)(pg_conn*)> connection_;
    };
}
