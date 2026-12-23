#include "PostgresUserStore.hpp"

#include <libpq-fe.h>

#include <stdexcept>

namespace poker::web
{
    namespace
    {
        constexpr const char* SCHEMA[] = {
            "CREATE TABLE IF NOT EXISTS users ("
            " id BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,"
            " name TEXT NOT NULL,"
            " password_hash TEXT NOT NULL,"
            " created_at TIMESTAMPTZ NOT NULL DEFAULT now(),"
            " last_login_at TIMESTAMPTZ)",
            "CREATE UNIQUE INDEX IF NOT EXISTS users_name ON users (lower(name))",
            "CREATE TABLE IF NOT EXISTS sessions ("
            " token_hash TEXT PRIMARY KEY,"
            " user_id BIGINT NOT NULL REFERENCES users ON DELETE CASCADE,"
            " expires_at TIMESTAMPTZ NOT NULL)",
            "CREATE TABLE IF NOT EXISTS game_seats ("
            " game_id TEXT NOT NULL, seat INT NOT NULL,"
            " user_id BIGINT NOT NULL REFERENCES users ON DELETE CASCADE,"
            " PRIMARY KEY (game_id, seat), UNIQUE (game_id, user_id))",
            "CREATE TABLE IF NOT EXISTS hands ("
            " user_id BIGINT NOT NULL REFERENCES users ON DELETE CASCADE,"
            " game_id TEXT NOT NULL, hand INT NOT NULL, variant TEXT NOT NULL,"
            " net BIGINT NOT NULL, events JSONB NOT NULL,"
            " played_at TIMESTAMPTZ NOT NULL DEFAULT now(),"
            " PRIMARY KEY (user_id, game_id, hand))",
        };
    }

    PostgresUserStore::PostgresUserStore(const std::string& connection)
        : connection_(PQconnectdb(connection.c_str()), PQfinish)
    {
        if (PQstatus(connection_.get()) != CONNECTION_OK)
        {
            throw std::runtime_error(std::string("cannot connect to PostgreSQL: ") + PQerrorMessage(connection_.get()));
        }
        run("SET client_min_messages = warning");
        for (const char* statement : SCHEMA) { run(statement); }
        run("DELETE FROM sessions WHERE expires_at < now()");
    }

    PostgresUserStore::Rows PostgresUserStore::run(const char* sql, const std::vector<std::string>& values)
    {
        if (PQstatus(connection_.get()) != CONNECTION_OK) { PQreset(connection_.get()); }
        std::vector<const char*> parameters;
        parameters.reserve(values.size());
        for (const auto& value : values) { parameters.push_back(value.c_str()); }

        const std::unique_ptr<PGresult, void (*)(PGresult*)> result(
            PQexecParams(connection_.get(), sql, static_cast<int>(parameters.size()), nullptr, parameters.data(), nullptr,
                         nullptr, 0),
            PQclear);
        const auto status = PQresultStatus(result.get());
        if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK)
        {
            throw std::runtime_error(std::string("database error: ") + PQerrorMessage(connection_.get()));
        }
        Rows rows(static_cast<std::size_t>(PQntuples(result.get())));
        for (int r = 0; r < PQntuples(result.get()); ++r)
        {
            for (int c = 0; c < PQnfields(result.get()); ++c)
            {
                rows[static_cast<std::size_t>(r)].emplace_back(PQgetvalue(result.get(), r, c));
            }
        }
        return rows;
    }

    std::optional<UserId> PostgresUserStore::createUser(const std::string& name, const std::string& passwordHash)
    {
        const auto rows = run("INSERT INTO users (name, password_hash) VALUES ($1, $2)"
                              " ON CONFLICT ((lower(name))) DO NOTHING RETURNING id",
                              {name, passwordHash});
        if (rows.empty()) { return std::nullopt; }
        return std::stoll(rows[0][0]);
    }

    std::optional<StoredUser> PostgresUserStore::findUser(const std::string& name)
    {
        const auto rows = run("SELECT id, name, password_hash FROM users WHERE lower(name) = lower($1)", {name});
        if (rows.empty()) { return std::nullopt; }
        return StoredUser{std::stoll(rows[0][0]), rows[0][1], rows[0][2]};
    }

    std::optional<StoredUser> PostgresUserStore::userForSession(const std::string& sessionHash)
    {
        const auto rows = run("SELECT u.id, u.name FROM sessions s JOIN users u ON u.id = s.user_id"
                              " WHERE s.token_hash = $1 AND s.expires_at > now()",
                              {sessionHash});
        if (rows.empty()) { return std::nullopt; }
        return StoredUser{std::stoll(rows[0][0]), rows[0][1], {}};
    }

    void PostgresUserStore::addSession(const std::string& sessionHash, UserId user)
    {
        run("INSERT INTO sessions (token_hash, user_id, expires_at) VALUES ($1, $2, now() + interval '30 days')",
            {sessionHash, std::to_string(user)});
        run("UPDATE users SET last_login_at = now() WHERE id = $1", {std::to_string(user)});
    }

    void PostgresUserStore::removeSession(const std::string& sessionHash)
    {
        run("DELETE FROM sessions WHERE token_hash = $1", {sessionHash});
    }

    void PostgresUserStore::claimSeat(const std::string& gameId, std::uint32_t seat, UserId user)
    {
        run("INSERT INTO game_seats (game_id, seat, user_id) VALUES ($1, $2, $3) ON CONFLICT DO NOTHING",
            {gameId, std::to_string(seat), std::to_string(user)});
    }

    std::map<std::uint32_t, UserId> PostgresUserStore::seatsOf(const std::string& gameId)
    {
        std::map<std::uint32_t, UserId> seats;
        for (const auto& row : run("SELECT seat, user_id FROM game_seats WHERE game_id = $1", {gameId}))
        {
            seats[static_cast<std::uint32_t>(std::stoul(row[0]))] = std::stoll(row[1]);
        }
        return seats;
    }

    void PostgresUserStore::recordHand(UserId user, const HandRecord& record)
    {
        run("INSERT INTO hands (user_id, game_id, hand, variant, net, events) VALUES ($1, $2, $3, $4, $5, $6)"
            " ON CONFLICT DO NOTHING",
            {std::to_string(user), record.gameId, std::to_string(record.hand), record.variant, std::to_string(record.net),
             record.events});
    }

    UserStats PostgresUserStore::statsOf(UserId user)
    {
        UserStats stats;
        const std::vector<std::string> id{std::to_string(user)};
        const auto totals = run("SELECT count(*), count(*) FILTER (WHERE net > 0), coalesce(sum(net), 0)::bigint"
                                " FROM hands WHERE user_id = $1",
                                id);
        stats.hands = std::stoll(totals.at(0)[0]);
        stats.handsWon = std::stoll(totals.at(0)[1]);
        stats.net = std::stoll(totals.at(0)[2]);
        for (const auto& row : run("SELECT variant, hand, net, to_char(played_at, 'YYYY-MM-DD HH24:MI') FROM hands"
                                   " WHERE user_id = $1 ORDER BY played_at DESC, hand DESC LIMIT 20",
                                   id))
        {
            stats.recent.push_back({row[0], std::stoll(row[1]), std::stoll(row[2]), row[3]});
        }
        return stats;
    }
}
