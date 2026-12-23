#include "AccountService.hpp"
#include "PostgresUserStore.hpp"
#include "WebApi.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <random>

using namespace poker::web;
using nlohmann::json;

namespace
{
    /// The same contract as the PostgreSQL store, in memory.
    class MemoryStore final : public IUserStore
    {
    public:
        std::optional<UserId> createUser(const std::string& name, const std::string& hash) override
        {
            if (findUser(name)) { return std::nullopt; }
            users.push_back({static_cast<UserId>(users.size() + 1), name, hash});
            return users.back().id;
        }
        std::optional<StoredUser> findUser(const std::string& name) override
        {
            for (const auto& user : users)
            {
                if (std::equal(user.name.begin(), user.name.end(), name.begin(), name.end(),
                               [](char a, char b) { return std::tolower(a) == std::tolower(b); }))
                {
                    return user;
                }
            }
            return std::nullopt;
        }
        std::optional<StoredUser> userForSession(const std::string& hash) override
        {
            const auto found = sessions.find(hash);
            if (found == sessions.end()) { return std::nullopt; }
            return users.at(static_cast<std::size_t>(found->second - 1));
        }
        void addSession(const std::string& hash, UserId user) override { sessions[hash] = user; }
        void removeSession(const std::string& hash) override { sessions.erase(hash); }
        void claimSeat(const std::string& game, std::uint32_t seat, UserId user) override
        {
            for (const auto& [id, linked] : seats[game])
            {
                if (linked == user) { return; }
            }
            seats[game].emplace(seat, user);
        }
        std::map<std::uint32_t, UserId> seatsOf(const std::string& game) override { return seats[game]; }
        void recordHand(UserId user, const HandRecord& record) override { hands.emplace_back(user, record); }
        UserStats statsOf(UserId user) override
        {
            UserStats stats;
            for (const auto& [id, hand] : hands)
            {
                if (id != user) { continue; }
                ++stats.hands;
                stats.handsWon += hand.net > 0 ? 1 : 0;
                stats.net += hand.net;
            }
            return stats;
        }

        std::vector<StoredUser> users;
        std::map<std::string, UserId> sessions;
        std::map<std::string, std::map<std::uint32_t, UserId>> seats;
        std::vector<std::pair<UserId, HandRecord>> hands;
    };

    ApiResponse send(WebApi& api, const std::string& method, const std::string& path, const std::string& session = "",
                     const std::string& body = "", const std::string& token = "")
    {
        return api.handle(ApiRequest{method, path, token, body, {}, session});
    }

    std::string credentials(const std::string& name, const std::string& password)
    {
        return json{{"username", name}, {"password", password}}.dump();
    }

    struct Fixture
    {
        MemoryStore store;
        AccountService accounts{store};
        WebApi api{makeOptions()};

        WebApi::Options makeOptions()
        {
            WebApi::Options options;
            options.accounts = &accounts;
            return options;
        }

        std::string registerUser(const std::string& name)
        {
            const auto response = send(api, "POST", "/api/auth/register", "", credentials(name, "correct horse"));
            EXPECT_EQ(response.status, 201) << response.body;
            return json::parse(response.body)["session"];
        }
    };
}

TEST(AccountTest, RegisterLoginAndLogout)
{
    Fixture f;
    f.registerUser("Ann");
    EXPECT_NE(f.store.users.at(0).passwordHash.find("$argon2id$"), std::string::npos) << "never the password itself";

    const auto login = send(f.api, "POST", "/api/auth/login", "", credentials("ann", "correct horse"));
    ASSERT_EQ(login.status, 200) << login.body;
    const std::string session = json::parse(login.body)["session"];
    EXPECT_EQ(f.store.sessions.count(session), 0U) << "only a hash of the session is stored";
    EXPECT_EQ(json::parse(send(f.api, "GET", "/api/me", session).body)["username"], "Ann");

    EXPECT_EQ(send(f.api, "POST", "/api/auth/logout", session).status, 200);
    EXPECT_EQ(send(f.api, "GET", "/api/me", session).status, 401);
}

TEST(AccountTest, RejectsBadAndDuplicateRegistrations)
{
    Fixture f;
    f.registerUser("Ann");
    const auto status = [&](const std::string& body) { return send(f.api, "POST", "/api/auth/register", "", body).status; };
    EXPECT_EQ(status(credentials("ANN", "correct horse")), 409);
    EXPECT_EQ(status(credentials("ab", "correct horse")), 400);
    EXPECT_EQ(status(credentials("bad name", "correct horse")), 400);
    EXPECT_EQ(status(credentials("Bob", "short")), 400);
    EXPECT_EQ(status("not json"), 400);
    EXPECT_EQ(f.store.users.size(), 1U);
}

TEST(AccountTest, WrongPasswordsLookLikeUnknownNamesAndAreLimited)
{
    Fixture f;
    f.registerUser("Ann");
    const auto login = [&](const std::string& name, const std::string& password) {
        return send(f.api, "POST", "/api/auth/login", "", credentials(name, password));
    };
    EXPECT_EQ(login("Ann", "wrong password").body, login("Nobody", "wrong password").body);
    for (int i = 1; i < AccountService::MAX_FAILURES; ++i) { EXPECT_EQ(login("Ann", "wrong password").status, 401); }
    EXPECT_EQ(login("Ann", "correct horse").status, 429);
}

TEST(AccountTest, GamesNeedALoginAndFinishedHandsAreRecordedForLinkedPlayers)
{
    Fixture f;
    const std::string settings = R"({"names":["Ann","Bob"]})";
    EXPECT_EQ(send(f.api, "POST", "/api/games", "", settings).status, 401);

    const std::string ann = f.registerUser("Ann");
    const std::string bob = f.registerUser("Bob");
    const json created = json::parse(send(f.api, "POST", "/api/games", ann, settings).body);
    const std::string path = "/api/games/" + created["gameId"].get<std::string>();
    const std::string first = created["players"][0]["token"];
    const std::string second = created["players"][1]["token"];
    EXPECT_EQ(send(f.api, "GET", path, "", "", first).status, 401) << "a seat link alone is not enough";

    ASSERT_EQ(send(f.api, "POST", path + "/start", ann, "", first).status, 200);
    // A shared device opening the other seat with the same login must not take it over.
    ASSERT_EQ(send(f.api, "GET", path, ann, "", second).status, 200);
    const json view = json::parse(send(f.api, "GET", path, bob, "", second).body);
    const bool annActs = view["currentPlayer"] == 1;
    ASSERT_EQ(send(f.api, "POST", path + "/action", annActs ? ann : bob, R"({"type":"fold"})", annActs ? first : second).status,
              200);

    ASSERT_EQ(f.store.hands.size(), 2U);
    EXPECT_EQ(f.store.hands[0].second.net + f.store.hands[1].second.net, 0);
    EXPECT_NE(f.store.hands[0].second.net, 0);
    const json stats = json::parse(send(f.api, "GET", "/api/me/stats", ann).body);
    EXPECT_EQ(stats["hands"], 1);
    // Ann's record must not hold Bob's cards.
    for (const auto& event : json::parse(f.store.hands[0].second.events))
    {
        if (event["type"] == "privateCardsDealt") { EXPECT_EQ(event["player"], f.store.hands[0].first == 1 ? 1 : 2); }
    }
}

// Runs only when POKER_TEST_DB names a database that may be written to, e.g. "dbname=poker_test".
TEST(PostgresUserStoreTest, KeepsUsersSessionsSeatsAndHands)
{
    const char* database = std::getenv("POKER_TEST_DB");
    if (database == nullptr) { GTEST_SKIP() << "POKER_TEST_DB is not set"; }
    PostgresUserStore store(database);
    const std::string name = "t" + std::to_string(std::random_device{}());
    const std::string game = name + "-game";

    const auto id = store.createUser(name, "hash");
    ASSERT_TRUE(id);
    std::string upper = name;
    upper[0] = 'T';
    EXPECT_FALSE(store.createUser(upper, "hash")) << "names ignore case";
    EXPECT_EQ(store.findUser(upper)->passwordHash, "hash");
    EXPECT_FALSE(store.findUser("x'; DROP TABLE users; --"));

    store.addSession(name, *id);
    EXPECT_EQ(store.userForSession(name)->name, name);
    store.removeSession(name);
    EXPECT_FALSE(store.userForSession(name));

    store.claimSeat(game, 1, *id);
    store.claimSeat(game, 2, *id);
    EXPECT_EQ(store.seatsOf(game), (std::map<std::uint32_t, UserId>{{1, *id}}));

    store.recordHand(*id, {game, 1, "holdem", 30, "[]"});
    store.recordHand(*id, {game, 1, "holdem", 30, "[]"});
    store.recordHand(*id, {game, 2, "holdem", -10, "[]"});
    const UserStats stats = store.statsOf(*id);
    EXPECT_EQ(stats.hands, 2);
    EXPECT_EQ(stats.handsWon, 1);
    EXPECT_EQ(stats.net, 20);
    EXPECT_EQ(stats.recent.size(), 2U);
}
