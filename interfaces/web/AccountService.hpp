#pragma once

#include "IUserStore.hpp"

#include <chrono>
#include <mutex>

namespace poker::web
{
    /// Registration, login and statistics over an IUserStore. Passwords are kept only as Argon2id
    /// hashes, and session tokens only as their hashes.
    ///
    ///   POST /api/auth/register  {"username","password"}  -> {"session","username"}
    ///   POST /api/auth/login     {"username","password"}  -> {"session","username"}
    ///   POST /api/auth/logout
    ///   GET  /api/me             -> {"username"}
    ///   GET  /api/me/stats       -> {"hands","handsWon","net","recent":[...]}
    class AccountService final : public IAccounts
    {
    public:
        static constexpr int MAX_FAILURES = 5;                     ///< Wrong passwords before a pause.
        static constexpr std::chrono::seconds LOCK_TIME{60};

        explicit AccountService(IUserStore& store);

        [[nodiscard]] ApiResponse handle(const ApiRequest& request) override;
        [[nodiscard]] std::optional<UserId> userForSession(const std::string& session) override;
        void claimSeat(const std::string& gameId, std::uint32_t seat, UserId user) override;
        [[nodiscard]] std::map<std::uint32_t, UserId> seatsOf(const std::string& gameId) override;
        void recordHand(UserId user, const HandRecord& record) override;

    private:
        struct Failures
        {
            int count = 0;
            std::chrono::steady_clock::time_point last;
        };

        ApiResponse enter(const ApiRequest& request, bool registering);
        ApiResponse startSession(UserId user, const std::string& name, int status);

        IUserStore& store_;
        std::mutex mutex_;   ///< Guards the store and the failure counts; never held while hashing.
        std::map<std::string, Failures> failures_;
        std::mutex hashing_;   ///< One password at a time: each hash needs 64 MB, so a burst must not stack them.
        std::string decoyHash_;   ///< Verified for unknown names, so they take as long as wrong passwords.
    };
}
