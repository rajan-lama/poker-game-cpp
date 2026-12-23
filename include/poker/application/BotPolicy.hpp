#pragma once

#include "poker/domain/GameConfig.hpp"
#include "poker/engine/GameView.hpp"
#include "poker/engine/PlayerAction.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <optional>

namespace poker::application
{
    /// The learned part of a computer player (DECISIONS.md D-30): a table of the average chips won,
    /// in big blinds, for each of a few betting choices in each of a few kinds of situation.
    /// Like the rule-based bot it only ever reads its own seat's view.
    class BotPolicy
    {
    public:
        enum class Choice : std::size_t { CheckOrFold, Call, RaiseSmall, RaiseBig };
        static constexpr std::size_t CHOICES = 4;
        /// stage x own hand strength x price to call x has chips in the round x several opponents
        static constexpr std::size_t STATES = 4 * 7 * 4 * 2 * 2;
        /// A value seen fewer times than this is too noisy to act on.
        static constexpr std::uint32_t MIN_VISITS = 30;

        /// The situation a betting view is in. The view must have legal actions.
        [[nodiscard]] static std::size_t stateOf(const engine::PlayerGameView& view, domain::GameVariant variant);
        /// The engine action a choice stands for, or nothing when the choice is not legal here.
        [[nodiscard]] static std::optional<engine::ActionKind> actionFor(Choice choice, const engine::PlayerGameView& view);

        /// The best-valued legal choice with enough visits; nothing if there is none.
        [[nodiscard]] std::optional<engine::ActionKind> bestAction(const engine::PlayerGameView& view,
                                                                   domain::GameVariant variant) const;
        [[nodiscard]] double value(std::size_t state, Choice choice) const;
        [[nodiscard]] std::uint32_t visits(std::size_t state, Choice choice) const;
        /// Moves a value toward an observed return.
        void learn(std::size_t state, Choice choice, double reward);

        void save(std::ostream& out, domain::GameVariant variant) const;
        /// Nothing if the text is not a complete policy for this variant.
        [[nodiscard]] static std::optional<BotPolicy> load(std::istream& in, domain::GameVariant variant);

    private:
        struct Cell
        {
            double value = 0.0;
            std::uint32_t visits = 0;
        };
        std::array<std::array<Cell, CHOICES>, STATES> table_{};
    };
}
