#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace poker::domain
{
    enum class Suit : std::uint8_t
    {
        Hearts,
        Diamonds,
        Clubs,
        Spades
    };

    /// Numeric values give the natural ordering. Ace is high here; the
    /// Ace-low straight is handled by the hand evaluator, not by Rank.
    enum class Rank : std::uint8_t
    {
        Two = 2,
        Three,
        Four,
        Five,
        Six,
        Seven,
        Eight,
        Nine,
        Ten,
        Jack,
        Queen,
        King,
        Ace
    };

    inline constexpr std::array<Suit, 4> ALL_SUITS{
        Suit::Hearts, Suit::Diamonds, Suit::Clubs, Suit::Spades};

    inline constexpr std::array<Rank, 13> ALL_RANKS{
        Rank::Two, Rank::Three, Rank::Four, Rank::Five, Rank::Six,
        Rank::Seven, Rank::Eight, Rank::Nine, Rank::Ten, Rank::Jack,
        Rank::Queen, Rank::King, Rank::Ace};

    /// An immutable playing card. Suit never determines poker hand strength.
    class Card
    {
    public:
        /// Throws std::invalid_argument if suit or rank is not a valid enumerator
        /// (possible only through an invalid cast).
        Card(Suit suit, Rank rank);

        [[nodiscard]] Suit getSuit() const noexcept { return suit_; }
        [[nodiscard]] Rank getRank() const noexcept { return rank_; }

        [[nodiscard]] bool equals(const Card& other) const noexcept { return *this == other; }

        /// Short readable form: rank character then suit letter, e.g. "As", "Td", "2h".
        [[nodiscard]] std::string toString() const;

        friend bool operator==(const Card&, const Card&) = default;

    private:
        Suit suit_;
        Rank rank_;
    };
}
