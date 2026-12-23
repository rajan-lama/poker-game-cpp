#pragma once

#include "poker/application/BotPolicy.hpp"
#include "poker/domain/Card.hpp"
#include "poker/domain/GameConfig.hpp"
#include "poker/engine/GameView.hpp"
#include "poker/engine/PlayerAction.hpp"

#include <variant>
#include <vector>

namespace poker::application
{
    /// The cards a computer player exchanges in Five-Card Draw; empty means standing pat.
    struct BotDraw
    {
        std::vector<domain::Card> discards;
    };

    using BotMove = std::variant<engine::ActionKind, BotDraw>;

    /// A simple computer player (DECISIONS.md D-29). It is given only the view a human in the
    /// same seat would get, so it cannot see hidden cards, and it chooses only from the legal
    /// actions in that view. The same view always gives the same move. Call it on the viewer's turn.
    /// With a policy, betting follows what was learned wherever it has seen enough (D-30), and the
    /// built-in rules otherwise. Draw exchanges always follow the rules.
    [[nodiscard]] BotMove chooseBotMove(const engine::PlayerGameView& view, domain::GameVariant variant,
                                        const BotPolicy* policy = nullptr);
}
