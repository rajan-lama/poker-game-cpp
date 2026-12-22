#pragma once

#include "poker/common/IRandomProvider.hpp"
#include "poker/common/Result.hpp"
#include "poker/domain/Deck.hpp"
#include "poker/domain/GameConfig.hpp"
#include "poker/domain/Hand.hpp"
#include "poker/domain/Player.hpp"
#include "poker/engine/DealerManager.hpp"
#include "poker/engine/GameEvent.hpp"
#include "poker/engine/GamePhase.hpp"
#include "poker/engine/GameView.hpp"
#include "poker/engine/PlayerAction.hpp"
#include "poker/engine/VariantLayout.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace poker::engine
{
    enum class EngineError
    {
        InvalidConfig,        ///< GameConfig::validate() failed; call it for details.
        UnsupportedVariant,   ///< Five-Card Draw arrives in Phase 9.
        InvalidPlayerCount,
        DuplicatePlayerId,
        InvalidPlayerName,
        InvalidDealerSeat,
        InvalidPhase,         ///< The operation is not allowed in the current phase.
        SessionOver,          ///< Fewer than two players can still play.
        UnknownPlayer,
        PlayerCannotAct,      ///< Folded, all-in, or not in this hand.
        NotPlayersTurn,
        UnsupportedAction,    ///< Only Fold exists until the BettingEngine (Phase 4).
        InternalError         ///< An impossible state; indicates a bug.
    };

    struct PlayerRegistration
    {
        domain::PlayerId id;
        std::string name;
        domain::PlayerType type = domain::PlayerType::Human;
    };

    /// Runs a game session: registers players, runs hands through the phases of
    /// the variant, deals cards, and decides whose turn it is.
    ///
    /// SCOPE (Phase 3). The engine does not move chips yet. Blinds and antes are
    /// not collected, there is no betting, and pots are not settled; those need
    /// the BettingEngine and PotManager ledger (Phases 4 and 5, DECISIONS.md D-16).
    /// Fold is the only action supported. Until betting can decide when a round is
    /// over, the caller moves a hand forward with advancePhase(); that method
    /// becomes internal once the BettingEngine drives progression.
    ///
    /// Every operation either succeeds, returning the events it produced, or
    /// fails without changing any game state.
    class GameEngine
    {
    public:
        using Events = std::vector<GameEvent>;

        GameEngine(GameEngine&&) noexcept = default;
        GameEngine& operator=(GameEngine&&) noexcept = default;
        GameEngine(const GameEngine&) = delete;
        GameEngine& operator=(const GameEngine&) = delete;

        /// Players are seated clockwise in registration order and each receives
        /// `config.startingChips`. `random` is used to shuffle every hand.
        [[nodiscard]] static common::Result<GameEngine, EngineError> create(
            domain::GameConfig config, std::vector<PlayerRegistration> registrations,
            std::unique_ptr<common::IRandomProvider> random);

        /// Valid while Waiting or after a hand Completed. Places or moves the
        /// button, shuffles, deals hole cards, and opens the first betting phase.
        [[nodiscard]] common::Result<Events, EngineError> startHand();

        /// The player whose turn it is submits an action. Only Fold is supported.
        [[nodiscard]] common::Result<Events, EngineError> processAction(const PlayerAction& action);

        /// Moves the current hand to its next phase, dealing community cards when
        /// the phase calls for them.
        [[nodiscard]] common::Result<Events, EngineError> advancePhase();

        [[nodiscard]] GamePhase phase() const noexcept { return phase_; }
        [[nodiscard]] std::size_t handNumber() const noexcept { return handNumber_; }
        [[nodiscard]] const domain::GameConfig& config() const noexcept { return config_; }
        [[nodiscard]] std::optional<domain::PlayerId> currentPlayer() const;
        [[nodiscard]] bool isSessionOver() const;

        [[nodiscard]] PublicGameView publicView() const;
        [[nodiscard]] common::Result<PlayerGameView, EngineError> playerView(domain::PlayerId viewer) const;

    private:
        GameEngine(domain::GameConfig config, std::vector<domain::Player> players,
                   std::unique_ptr<common::IRandomProvider> random);

        [[nodiscard]] std::optional<std::size_t> seatOf(domain::PlayerId id) const;
        [[nodiscard]] SeatMask playingMask() const;
        [[nodiscard]] SeatMask canActMask() const;
        [[nodiscard]] std::size_t contenderCount() const;
        void transitionTo(GamePhase next, Events& events);
        void openBetting(std::optional<std::size_t> firstActor, Events& events);

        domain::GameConfig config_;
        VariantLayout layout_;
        std::vector<domain::Player> players_;
        std::unique_ptr<common::IRandomProvider> random_;
        DealerManager dealerManager_;
        domain::Deck deck_;
        domain::Hand community_;
        GamePhase phase_ = GamePhase::Waiting;
        std::size_t handNumber_ = 0;
        std::optional<BlindPositions> positions_;
        std::vector<bool> inHand_;
        std::optional<std::size_t> currentSeat_;
        bool endedWithoutShowdown_ = false;
    };
}
