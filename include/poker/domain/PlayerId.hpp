#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

namespace poker::domain
{
    /// Identifies a player within a game. Uniqueness is enforced where players
    /// are registered, not by this type.
    class PlayerId
    {
    public:
        explicit constexpr PlayerId(std::uint32_t value) noexcept : value_(value) {}

        [[nodiscard]] constexpr std::uint32_t value() const noexcept { return value_; }

        friend constexpr auto operator<=>(const PlayerId&, const PlayerId&) = default;

    private:
        std::uint32_t value_;
    };
}

template <>
struct std::hash<poker::domain::PlayerId>
{
    std::size_t operator()(const poker::domain::PlayerId& id) const noexcept
    {
        return std::hash<std::uint32_t>{}(id.value());
    }
};
