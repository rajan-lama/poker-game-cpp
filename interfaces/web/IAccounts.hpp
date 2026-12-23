#pragma once

#include "Api.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>

namespace poker::web
{
    using UserId = std::int64_t;

    /// One finished hand of one logged-in player.
    struct HandRecord
    {
        std::string gameId;
        std::size_t hand = 0;
        std::string variant;
        std::int64_t net = 0;   ///< Chips won (or lost, if negative) in this hand.
        std::string events;     ///< JSON array: what this player saw.
    };

    /// What the game API needs from accounts (DECISIONS.md D-31). Implementations are thread-safe.
    /// Failures of the underlying storage are thrown as std::exception.
    class IAccounts
    {
    public:
        virtual ~IAccounts() = default;

        /// The /api/auth/... and /api/me/... endpoints.
        [[nodiscard]] virtual ApiResponse handle(const ApiRequest& request) = 0;
        [[nodiscard]] virtual std::optional<UserId> userForSession(const std::string& session) = 0;
        /// Links a seat to a user. Ignored if the seat or the user already has a link in this game.
        virtual void claimSeat(const std::string& gameId, std::uint32_t seat, UserId user) = 0;
        [[nodiscard]] virtual std::map<std::uint32_t, UserId> seatsOf(const std::string& gameId) = 0;
        virtual void recordHand(UserId user, const HandRecord& record) = 0;
    };
}
