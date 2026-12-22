#pragma once

#include "poker/common/Result.hpp"
#include "poker/domain/ChipAmount.hpp"
#include "poker/domain/GameConfig.hpp"
#include "poker/domain/Player.hpp"
#include "poker/engine/ActionError.hpp"
#include "poker/engine/DealerManager.hpp"
#include "poker/engine/PlayerAction.hpp"
#include "poker/engine/SeatOrder.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace poker::engine
{
    /// The betting settings the engine needs, taken from the game configuration.
    struct BettingRules
    {
        domain::BettingStructure structure = domain::BettingStructure::NoLimit;
        domain::ChipAmount minimumBet{10};   ///< The big blind: smallest opening bet and first minimum raise.
        domain::FixedLimitConfig fixedLimit;

        [[nodiscard]] static BettingRules fromConfig(const domain::GameConfig& config)
        {
            return BettingRules{config.bettingStructure, config.bigBlind, config.fixedLimit};
        }
    };

    struct ActionOutcome
    {
        domain::ChipAmount committed;   ///< Chips moved from the stack this action.
        bool wentAllIn = false;
        bool raisedBet = false;         ///< The bet level went up (a bet or a raise, full or short).
        bool fullRaise = false;         ///< The increase was a full bet or raise.
    };

    /// What the player to act may do. All amounts are in chips. Bet and raise ranges
    /// are already limited by the player's stack: when the stack cannot reach the
    /// normal minimum, the minimum equals the maximum and the move is an all-in.
    struct LegalActions
    {
        bool canFold = false;
        bool canCheck = false;
        bool canCall = false;
        domain::ChipAmount callAmount;       ///< What a call costs (all remaining chips if short).

        bool canBet = false;
        domain::ChipAmount minBet;
        domain::ChipAmount maxBet;

        bool canRaise = false;
        domain::ChipAmount minRaiseTo;       ///< Total bet level, not an increment.
        domain::ChipAmount maxRaiseTo;

        bool canAllIn = false;
        domain::ChipAmount allInTotal;       ///< The player's round total if they go all-in.
    };

    /// Validates and applies betting actions and tracks the contribution ledger.
    ///
    /// Owns, for the current hand: each seat's contribution to the current round and
    /// to the whole hand (antes, blinds, bets), the current bet level, the last full
    /// raise, and who still owes a response (DECISIONS.md D-04, D-13, D-16). It moves
    /// chips between a player's stack and the ledger and sets Folded/AllIn statuses,
    /// but it does not deal cards, choose phases, or award pots.
    ///
    /// Reopening model: a full raise reopens betting for everyone. A short all-in
    /// raise does not change the minimum raise, and a player who already acted may
    /// only call or fold unless the bet level has since risen by at least one full
    /// raise increment (so several short raises can add up to a reopening).
    ///
    /// Every rejected action leaves all state unchanged.
    class BettingEngine
    {
    public:
        BettingEngine(BettingRules rules, std::size_t seatCount);

        /// Starts a new hand: clears the ledger and collects antes. Each ante is
        /// min(ante, stack); a player who pays all their chips is all-in. Antes
        /// count toward the pot but not toward any bet level.
        void beginHand(std::vector<domain::Player>& players, const SeatMask& inHand, domain::ChipAmount ante);

        /// Starts the pre-flop round: posts the blinds (a short blind posts what the
        /// player has and is all-in) and sets the bet level to the full big blind.
        /// `fixedBetSize` is the Fixed-Limit bet size for this round.
        void beginPreFlopRound(std::vector<domain::Player>& players, const BlindPositions& positions,
                               domain::ChipAmount smallBlind, domain::ChipAmount bigBlind,
                               domain::ChipAmount fixedBetSize);

        /// Starts a later round: no wager outstanding, first action left of the dealer.
        void beginPostFlopRound(std::vector<domain::Player>& players, std::size_t dealer,
                                domain::ChipAmount fixedBetSize);

        /// Applies `action` for `seat`, who must be the current actor.
        [[nodiscard]] common::Result<ActionOutcome, ActionError> apply(std::vector<domain::Player>& players,
                                                                      std::size_t seat, const ActionKind& action);

        [[nodiscard]] LegalActions legalActions(const std::vector<domain::Player>& players, std::size_t seat) const;

        // --- Queries
        [[nodiscard]] bool isRoundActive() const noexcept { return roundActive_; }
        [[nodiscard]] bool isRoundComplete() const noexcept { return roundActive_ && !currentActor_.has_value(); }
        [[nodiscard]] std::optional<std::size_t> currentActor() const noexcept { return currentActor_; }
        [[nodiscard]] domain::ChipAmount currentBet() const;
        [[nodiscard]] domain::ChipAmount amountToCall(std::size_t seat) const;
        [[nodiscard]] domain::ChipAmount roundContribution(std::size_t seat) const;
        [[nodiscard]] domain::ChipAmount handContribution(std::size_t seat) const;
        [[nodiscard]] std::vector<domain::ChipAmount> handContributions() const;
        [[nodiscard]] domain::ChipAmount totalPot() const;
        [[nodiscard]] domain::ChipAmount minimumRaiseIncrement() const;
        [[nodiscard]] std::size_t betsInRound() const noexcept { return betsInRound_; }

    private:
        using Chips = std::int64_t;

        struct Plan
        {
            enum class Kind { Fold, Check, Call, Bet, Raise };
            Kind kind = Kind::Fold;
            Chips additional = 0;
            Chips newTotal = 0;
            bool allIn = false;
            bool full = false;
        };

        struct Bounds
        {
            Chips minTotal = 0;
            Chips maxTotal = 0;
        };

        [[nodiscard]] common::Result<Plan, ActionError> plan(const std::vector<domain::Player>& players,
                                                             std::size_t seat, const ActionKind& action) const;
        [[nodiscard]] common::Result<Plan, ActionError> planAggressive(
            const std::vector<domain::Player>& players, std::size_t seat, bool isBet, Chips newTotal) const;
        [[nodiscard]] Bounds bounds(Chips roundContribution, Chips stack, bool isBet) const;
        [[nodiscard]] bool raiseAllowed(std::size_t seat) const;
        [[nodiscard]] bool capReached(const std::vector<domain::Player>& players) const;
        [[nodiscard]] std::size_t contenders(const std::vector<domain::Player>& players) const;
        [[nodiscard]] bool canAct(const std::vector<domain::Player>& players, std::size_t seat) const;
        [[nodiscard]] Chips fullIncrement() const;

        void resetRound(Chips fixedBetSize);
        void commit(std::vector<domain::Player>& players, std::size_t seat, Chips amount, bool countsForRound);
        void startRoundActors(const std::vector<domain::Player>& players, std::size_t anchorSeat);
        void chooseNextActor(const std::vector<domain::Player>& players, std::size_t after);

        BettingRules rules_;
        std::size_t seatCount_;
        SeatMask inHand_;
        bool roundActive_ = false;

        Chips currentBet_ = 0;
        Chips lastFullRaise_ = 0;
        Chips lastFullLevel_ = 0;
        Chips fixedBetSize_ = 0;
        std::size_t betsInRound_ = 0;

        std::vector<Chips> roundContribution_;
        std::vector<Chips> handContribution_;
        std::vector<Chips> levelAtLastAction_;
        std::vector<bool> hasActed_;
        std::vector<bool> pending_;
        std::optional<std::size_t> currentActor_;
    };
}
