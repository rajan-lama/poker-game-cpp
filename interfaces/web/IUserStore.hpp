#pragma once

#include "IAccounts.hpp"

#include <string>
#include <vector>

namespace poker::web
{
    struct StoredUser
    {
        UserId id = 0;
        std::string name;
        std::string passwordHash;
    };

    struct UserStats
    {
        std::int64_t hands = 0;
        std::int64_t handsWon = 0;
        std::int64_t net = 0;
        struct Recent
        {
            std::string variant;
            std::int64_t hand = 0;
            std::int64_t net = 0;
            std::string playedAt;
        };
        std::vector<Recent> recent;   ///< Newest first, at most 20.
    };

    /// Persistence for accounts. It stores what it is given: hashing and validation happen above it.
    class IUserStore
    {
    public:
        virtual ~IUserStore() = default;

        /// Nothing if the name is taken (names are compared ignoring case).
        [[nodiscard]] virtual std::optional<UserId> createUser(const std::string& name, const std::string& passwordHash) = 0;
        [[nodiscard]] virtual std::optional<StoredUser> findUser(const std::string& name) = 0;
        [[nodiscard]] virtual std::optional<StoredUser> userForSession(const std::string& sessionHash) = 0;
        virtual void addSession(const std::string& sessionHash, UserId user) = 0;   ///< Also notes the login time.
        virtual void removeSession(const std::string& sessionHash) = 0;
        virtual void claimSeat(const std::string& gameId, std::uint32_t seat, UserId user) = 0;
        [[nodiscard]] virtual std::map<std::uint32_t, UserId> seatsOf(const std::string& gameId) = 0;
        virtual void recordHand(UserId user, const HandRecord& record) = 0;
        [[nodiscard]] virtual UserStats statsOf(UserId user) = 0;
    };
}
