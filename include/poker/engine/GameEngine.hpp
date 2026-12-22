#pragma once

#include "poker/common/IRandomProvider.hpp"
#include "poker/common/Result.hpp"
#include "poker/domain/Deck.hpp"
#include "poker/domain/GameConfig.hpp"
#include "poker/domain/Hand.hpp"
#include "poker/domain/Player.hpp"
#include "poker/engine/ActionError.hpp"
#include "poker/engine/BettingEngine.hpp"
#include "poker/engine/DealerManager.hpp"
#include "poker/engine/GameEvent.hpp"
#include "poker/engine/GamePhase.hpp"
#include "poker/engine/GameView.hpp"
#include "poker/engine/PlayerAction.hpp"
#include "poker/engine/DrawError.hpp"
#include "poker/evaluation/HandEvaluationResult.hpp"
#include "poker/rules/IGameRules.hpp"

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
        UnsupportedVariant,   ///< No rules exist for the configured variant.
        InvalidPlayerCount,
        DuplicatePlayerId,
        InvalidPlayerName,
        InvalidStartingChips, ///< A player's own buy-in is zero.
        InvalidDealerSeat,
        InvalidPhase,         ///< The operation is not allowed in the current phase.
        SessionOver,          ///< Fewer than two players can still play.
        UnknownPlayer,        ///< No such player at this table.
        InternalError         ///< An impossible state; indicates a bug.
    };

    struct PlayerRegistration
    {
        domain::PlayerId id;
        std::string name;
        domain::PlayerType type = domain::PlayerType::Human;
        /// This player's buy-in. Empty means GameConfig::startingChips. Must not be zero.
        std::optional<domain::ChipAmount> startingChips = std::nullopt;
    };

    /// Runs a game session: registers players, plays hands through the phases of the
    /// variant, and settles them.
    ///
    /// The engine owns the whole hand: it deals, collects antes and blinds, runs each
    /// betting round through the BettingEngine, deals the next street when a round ends
    /// (running the board out when nobody can bet any more), evaluates showdowns, splits
    /// pots through the PotManager, and eliminates players who lose their last chip.
    /// Nothing outside the engine can change chips, cards, statuses or phases (AGENTS.md §3.5).
    ///
    /// Every operation either succeeds, returning the events it produced, or fails
    /// without changing any game state.
    ///
    /// Variant differences (cards dealt, blinds or antes only, the street sequence, the
    /// draw) come from an IGameRules object; the lifecycle is the same for every variant.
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

        /// Valid while Waiting or after a hand Completed. Places or moves the button,
        /// collects antes and blinds, shuffles, deals hole cards, and opens pre-flop betting.
        /// If every remaining player is all-in from the forced bets, the hand plays out at once.
        [[nodiscard]] common::Result<Events, EngineError> startHand();

        /// During the Draw phase of Five-Card Draw, the player whose turn it is exchanges
        /// `discards` (zero to GameConfig::maxDrawCards of their own cards) for new ones.
        /// The replacements are private to that player. When the last player has drawn,
        /// the second betting round opens.
        [[nodiscard]] common::Result<Events, DrawError> processDraw(domain::PlayerId player,
                                                                    const std::vector<domain::Card>& discards);

        /// The player whose turn it is submits an action. The hand then advances as far as
        /// it can: to the next player, the next street, or, when the hand ends, settlement.
        [[nodiscard]] common::Result<Events, ActionError> processAction(const PlayerAction& action);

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
        [[nodiscard]] std::size_t contenderCount() const;
        [[nodiscard]] std::size_t ableToActCount() const;
        [[nodiscard]] domain::ChipAmount fixedBetSize(GamePhase phase) const;
        void transitionTo(GamePhase next, Events& events);

        /// Moves the hand forward until a player must act or the hand is finished.
        void continueHand(Events& events);
        void dealNextStreet(std::size_t count, Events& events);
        void beginDraw(Events& events);
        void beginBettingRound(Events& events);
        void runShowdown(Events& events);
        void endWithoutShowdown(Events& events);
        void settleAndComplete(const std::vector<std::optional<evaluation::HandEvaluationResult>>& hands,
                               Events& events);

        domain::GameConfig config_;
        std::unique_ptr<const rules::IGameRules> rules_;
        std::vector<domain::Player> players_;
        std::unique_ptr<common::IRandomProvider> random_;
        DealerManager dealerManager_;
        BettingEngine betting_;
        domain::Deck deck_;
        domain::Hand community_;
        GamePhase phase_ = GamePhase::Waiting;
        std::size_t handNumber_ = 0;
        std::optional<BlindPositions> positions_;
        std::vector<bool> inHand_;
        std::vector<std::size_t> drawQueue_;   ///< Seats still to draw, in turn order.
        std::vector<domain::Card> muck_;       ///< Discards, reshuffled into the stock only if it runs dry.
        bool roundOpen_ = false;          ///< A betting round is in progress.
        bool handSettled_ = false;        ///< The hand's pot has been paid out.
        bool endedWithoutShowdown_ = false;
    };
}
