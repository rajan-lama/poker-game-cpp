#include "poker/engine/BettingEngine.hpp"

#include "poker/engine/TurnManager.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace poker::engine
{
    using domain::BettingStructure;
    using domain::ChipAmount;
    using domain::HandStatus;
    using domain::Player;

    namespace
    {
        using Chips = std::int64_t;
        constexpr Chips CHIPS_MAX = std::numeric_limits<Chips>::max();

        Chips saturatingAdd(Chips a, Chips b) noexcept { return a > CHIPS_MAX - b ? CHIPS_MAX : a + b; }

        Chips stackOf(const Player& player) noexcept { return player.getChipBalance().value(); }

        ChipAmount chips(Chips value) { return ChipAmount(value < 0 ? 0 : value); }

        template <typename T>
        using Res = common::Result<T, ActionError>;
    }

    BettingEngine::BettingEngine(BettingRules rules, std::size_t seatCount)
        : rules_(rules),
          seatCount_(seatCount),
          inHand_(seatCount, false),
          roundContribution_(seatCount, 0),
          handContribution_(seatCount, 0),
          levelAtLastAction_(seatCount, 0),
          hasActed_(seatCount, false),
          pending_(seatCount, false)
    {
    }

    // ------------------------------------------------------------ queries

    ChipAmount BettingEngine::currentBet() const { return chips(currentBet_); }

    ChipAmount BettingEngine::amountToCall(std::size_t seat) const
    {
        return chips(seat < seatCount_ ? std::max<Chips>(0, currentBet_ - roundContribution_[seat]) : 0);
    }

    ChipAmount BettingEngine::roundContribution(std::size_t seat) const
    {
        return chips(seat < seatCount_ ? roundContribution_[seat] : 0);
    }

    ChipAmount BettingEngine::handContribution(std::size_t seat) const
    {
        return chips(seat < seatCount_ ? handContribution_[seat] : 0);
    }

    std::vector<ChipAmount> BettingEngine::handContributions() const
    {
        std::vector<ChipAmount> out;
        for (const Chips value : handContribution_) { out.push_back(chips(value)); }
        return out;
    }

    ChipAmount BettingEngine::totalPot() const
    {
        Chips total = 0;
        for (const Chips value : handContribution_) { total = saturatingAdd(total, value); }
        return chips(total);
    }

    ChipAmount BettingEngine::minimumRaiseIncrement() const { return chips(fullIncrement()); }

    BettingEngine::Chips BettingEngine::fullIncrement() const
    {
        return rules_.structure == BettingStructure::FixedLimit ? fixedBetSize_ : lastFullRaise_;
    }

    // ------------------------------------------------------------ helpers

    bool BettingEngine::canAct(const std::vector<Player>& players, std::size_t seat) const
    {
        return seat < seatCount_ && inHand_[seat] && players[seat].isActive();
    }

    std::size_t BettingEngine::contenders(const std::vector<Player>& players) const
    {
        std::size_t count = 0;
        for (std::size_t seat = 0; seat < seatCount_; ++seat)
        {
            if (inHand_[seat] && !players[seat].isFolded()) { ++count; }
        }
        return count;
    }

    bool BettingEngine::raiseAllowed(std::size_t seat) const
    {
        return !hasActed_[seat] || currentBet_ - levelAtLastAction_[seat] >= fullIncrement();
    }

    bool BettingEngine::capReached(const std::vector<Player>& players) const
    {
        if (rules_.structure != BettingStructure::FixedLimit) { return false; }
        const bool headsUp = contenders(players) == 2;
        if (headsUp && !rules_.fixedLimit.capAppliesHeadsUp) { return false; }
        return betsInRound_ >= rules_.fixedLimit.maxBetsPerRound;
    }

    BettingEngine::Bounds BettingEngine::bounds(Chips roundContribution, Chips stack, bool isBet) const
    {
        const Chips stackTotal = saturatingAdd(roundContribution, stack);
        const Chips pot = totalPot().value();
        const Chips toCall = std::max<Chips>(0, currentBet_ - roundContribution);
        Bounds b;
        switch (rules_.structure)
        {
        case BettingStructure::NoLimit:
            b.minTotal = isBet ? rules_.minimumBet.value() : saturatingAdd(currentBet_, lastFullRaise_);
            b.maxTotal = stackTotal;
            break;
        case BettingStructure::PotLimit:
            b.minTotal = isBet ? rules_.minimumBet.value() : saturatingAdd(currentBet_, lastFullRaise_);
            // Maximum raise-to = current bet + pot + amount to call (DECISIONS.md D-13).
            b.maxTotal = isBet ? pot : saturatingAdd(saturatingAdd(currentBet_, pot), toCall);
            b.maxTotal = std::max(b.maxTotal, b.minTotal);
            break;
        case BettingStructure::FixedLimit:
            b.minTotal = isBet ? fixedBetSize_ : saturatingAdd(lastFullLevel_, fixedBetSize_);
            b.maxTotal = b.minTotal;
            break;
        }
        return b;
    }

    // ------------------------------------------------------------ planning (no mutation)

    common::Result<BettingEngine::Plan, ActionError> BettingEngine::planAggressive(
        const std::vector<Player>& players, std::size_t seat, bool isBet, Chips newTotal) const
    {
        using R = Res<Plan>;
        const Chips rc = roundContribution_[seat];
        const Chips stack = stackOf(players[seat]);
        const Chips additional = newTotal - rc;
        if (additional > stack) { return R::failure(ActionError::InsufficientChips); }
        const bool allIn = additional == stack;

        if (!isBet && !raiseAllowed(seat)) { return R::failure(ActionError::BettingNotReopened); }
        if (capReached(players)) { return R::failure(ActionError::RaiseCapReached); }

        const Bounds limits = bounds(rc, stack, isBet);
        if (newTotal > limits.maxTotal) { return R::failure(ActionError::AboveMaximum); }
        if (!allIn && newTotal < limits.minTotal) { return R::failure(ActionError::BelowMinimum); }

        Plan p;
        p.kind = isBet ? Plan::Kind::Bet : Plan::Kind::Raise;
        p.additional = additional;
        p.newTotal = newTotal;
        p.allIn = allIn;
        p.full = newTotal >= limits.minTotal;
        return R::success(p);
    }

    common::Result<BettingEngine::Plan, ActionError> BettingEngine::plan(const std::vector<Player>& players,
                                                                         std::size_t seat,
                                                                         const ActionKind& action) const
    {
        using R = Res<Plan>;
        if (!roundActive_) { return R::failure(ActionError::NoActiveRound); }
        if (seat >= seatCount_ || !inHand_[seat]) { return R::failure(ActionError::InvalidSeat); }
        if (!canAct(players, seat)) { return R::failure(ActionError::PlayerCannotAct); }
        if (currentActor_ != seat) { return R::failure(ActionError::NotPlayersTurn); }

        const Chips rc = roundContribution_[seat];
        const Chips stack = stackOf(players[seat]);
        const Chips toCall = std::max<Chips>(0, currentBet_ - rc);

        if (std::holds_alternative<Fold>(action))
        {
            Plan p;
            p.kind = Plan::Kind::Fold;
            return R::success(p);
        }
        if (std::holds_alternative<Check>(action))
        {
            if (toCall > 0) { return R::failure(ActionError::CannotCheck); }
            Plan p;
            p.kind = Plan::Kind::Check;
            p.newTotal = rc;
            return R::success(p);
        }
        if (std::holds_alternative<Call>(action))
        {
            if (toCall == 0) { return R::failure(ActionError::NothingToCall); }
            Plan p;
            p.kind = Plan::Kind::Call;
            p.additional = std::min(toCall, stack);
            p.newTotal = rc + p.additional;
            p.allIn = p.additional == stack;
            return R::success(p);
        }
        if (const auto* bet = std::get_if<Bet>(&action))
        {
            if (currentBet_ > 0) { return R::failure(ActionError::BetNotAllowed); }
            if (bet->amount.isZero()) { return R::failure(ActionError::InvalidAmount); }
            return planAggressive(players, seat, true, saturatingAdd(rc, bet->amount.value()));
        }
        if (const auto* raise = std::get_if<Raise>(&action))
        {
            if (currentBet_ == 0) { return R::failure(ActionError::NothingToRaise); }
            if (raise->raiseTo.value() <= currentBet_) { return R::failure(ActionError::InvalidAmount); }
            return planAggressive(players, seat, false, raise->raiseTo.value());
        }

        // All-in: everything the player has left.
        const Chips newTotal = saturatingAdd(rc, stack);
        if (newTotal <= currentBet_)
        {
            Plan p;
            p.kind = Plan::Kind::Call;
            p.additional = stack;
            p.newTotal = newTotal;
            p.allIn = true;
            return R::success(p);
        }
        return planAggressive(players, seat, currentBet_ == 0, newTotal);
    }

    LegalActions BettingEngine::legalActions(const std::vector<Player>& players, std::size_t seat) const
    {
        LegalActions legal;
        if (!roundActive_ || seat >= seatCount_ || currentActor_ != seat || !canAct(players, seat))
        {
            return legal;
        }

        const Chips rc = roundContribution_[seat];
        const Chips stack = stackOf(players[seat]);
        const Chips stackTotal = saturatingAdd(rc, stack);
        const Chips toCall = std::max<Chips>(0, currentBet_ - rc);

        legal.canFold = true;
        legal.canCheck = toCall == 0;
        if (toCall > 0)
        {
            legal.canCall = true;
            legal.callAmount = chips(std::min(toCall, stack));
        }

        const bool capped = capReached(players);
        if (currentBet_ == 0)
        {
            if (stack > 0 && !capped)
            {
                const Bounds limits = bounds(rc, stack, true);
                legal.canBet = true;
                legal.minBet = chips(std::min(limits.minTotal, stackTotal) - rc);
                legal.maxBet = chips(std::min(limits.maxTotal, stackTotal) - rc);
            }
        }
        else if (stackTotal > currentBet_ && raiseAllowed(seat) && !capped)
        {
            const Bounds limits = bounds(rc, stack, false);
            legal.canRaise = true;
            legal.minRaiseTo = chips(std::min(limits.minTotal, stackTotal));
            legal.maxRaiseTo = chips(std::min(limits.maxTotal, stackTotal));
        }

        if (const auto allIn = plan(players, seat, AllIn{}))
        {
            legal.canAllIn = true;
            legal.allInTotal = chips(allIn.value().newTotal);
        }
        return legal;
    }

    // ------------------------------------------------------------ mutation

    void BettingEngine::commit(std::vector<Player>& players, std::size_t seat, Chips amount, bool countsForRound)
    {
        if (amount > 0 && !players[seat].debitChips(chips(amount)))
        {
            throw std::logic_error("BettingEngine: validated amount could not be debited");
        }
        handContribution_[seat] += amount;
        if (countsForRound) { roundContribution_[seat] += amount; }
        if (stackOf(players[seat]) == 0 && players[seat].getHandStatus() == HandStatus::Active)
        {
            if (!players[seat].setHandStatus(HandStatus::AllIn))
            {
                throw std::logic_error("BettingEngine: could not mark player all-in");
            }
        }
    }

    void BettingEngine::beginHand(std::vector<Player>& players, const SeatMask& inHand, ChipAmount ante)
    {
        if (inHand.size() != seatCount_ || players.size() != seatCount_)
        {
            throw std::invalid_argument("BettingEngine::beginHand: table size mismatch");
        }
        inHand_ = inHand;
        roundActive_ = false;
        currentActor_.reset();
        std::fill(handContribution_.begin(), handContribution_.end(), 0);
        resetRound(0);
        for (std::size_t seat = 0; seat < seatCount_; ++seat)
        {
            if (inHand_[seat] && !ante.isZero())
            {
                commit(players, seat, std::min(ante.value(), stackOf(players[seat])), false);
            }
        }
    }

    void BettingEngine::resetRound(Chips fixedBetSize)
    {
        std::fill(roundContribution_.begin(), roundContribution_.end(), 0);
        std::fill(levelAtLastAction_.begin(), levelAtLastAction_.end(), 0);
        std::fill(hasActed_.begin(), hasActed_.end(), false);
        std::fill(pending_.begin(), pending_.end(), false);
        currentBet_ = 0;
        lastFullRaise_ = rules_.minimumBet.value();
        lastFullLevel_ = 0;
        fixedBetSize_ = fixedBetSize;
        betsInRound_ = 0;
        currentActor_.reset();
    }

    void BettingEngine::startRoundActors(const std::vector<Player>& players, std::size_t anchorSeat)
    {
        SeatMask able(seatCount_, false);
        std::size_t ableCount = 0;
        for (std::size_t seat = 0; seat < seatCount_; ++seat)
        {
            able[seat] = canAct(players, seat);
            if (able[seat]) { ++ableCount; }
        }
        const bool someoneToBetAgainst = contenders(players) >= 2;
        for (std::size_t seat = 0; seat < seatCount_; ++seat)
        {
            // A lone player who can act owes a response only if a wager is waiting for them.
            pending_[seat] = someoneToBetAgainst && able[seat] &&
                             (ableCount >= 2 || roundContribution_[seat] < currentBet_);
        }
        roundActive_ = true;
        chooseNextActor(players, anchorSeat);
    }

    void BettingEngine::chooseNextActor(const std::vector<Player>& players, std::size_t after)
    {
        SeatMask owing(seatCount_, false);
        for (std::size_t seat = 0; seat < seatCount_; ++seat)
        {
            owing[seat] = pending_[seat] && canAct(players, seat);
        }
        currentActor_ = TurnManager::nextToAct(owing, after);
    }

    void BettingEngine::beginPreFlopRound(std::vector<Player>& players, const BlindPositions& positions,
                                          ChipAmount smallBlind, ChipAmount bigBlind, ChipAmount fixedBetSize)
    {
        resetRound(fixedBetSize.value());
        commit(players, positions.smallBlind, std::min(smallBlind.value(), stackOf(players[positions.smallBlind])), true);
        commit(players, positions.bigBlind, std::min(bigBlind.value(), stackOf(players[positions.bigBlind])), true);

        // Even if a blind was posted short, everyone else must still match the full big blind.
        currentBet_ = bigBlind.value();
        lastFullRaise_ = bigBlind.value();
        lastFullLevel_ = bigBlind.value();
        betsInRound_ = 1;   // the big blind counts as the first bet
        startRoundActors(players, positions.bigBlind);
    }

    void BettingEngine::beginPostFlopRound(std::vector<Player>& players, std::size_t dealer, ChipAmount fixedBetSize)
    {
        resetRound(fixedBetSize.value());
        startRoundActors(players, dealer);
    }

    common::Result<ActionOutcome, ActionError> BettingEngine::apply(std::vector<Player>& players, std::size_t seat,
                                                                   const ActionKind& action)
    {
        using R = Res<ActionOutcome>;
        const auto planned = plan(players, seat, action);
        if (!planned) { return R::failure(planned.error()); }
        const Plan p = planned.value();

        ActionOutcome outcome;
        outcome.committed = chips(p.additional);
        outcome.wentAllIn = p.allIn;

        if (p.kind == Plan::Kind::Fold)
        {
            if (!players[seat].setHandStatus(HandStatus::Folded))
            {
                throw std::logic_error("BettingEngine: could not fold an active player");
            }
        }
        else
        {
            commit(players, seat, p.additional, true);
        }

        const bool aggressive = p.kind == Plan::Kind::Bet || p.kind == Plan::Kind::Raise;
        if (aggressive)
        {
            const Chips oldBet = currentBet_;
            currentBet_ = p.newTotal;
            outcome.raisedBet = true;
            outcome.fullRaise = p.full;
            if (p.full)
            {
                lastFullRaise_ = p.kind == Plan::Kind::Bet ? p.newTotal : p.newTotal - oldBet;
                lastFullLevel_ = p.newTotal;
                ++betsInRound_;
            }
            // Everyone else still in the hand must now answer the higher bet.
            for (std::size_t other = 0; other < seatCount_; ++other)
            {
                if (other != seat && canAct(players, other)) { pending_[other] = true; }
            }
        }

        hasActed_[seat] = true;
        levelAtLastAction_[seat] = currentBet_;
        pending_[seat] = false;
        if (contenders(players) <= 1)
        {
            std::fill(pending_.begin(), pending_.end(), false);   // everyone else folded
        }
        chooseNextActor(players, seat);
        return R::success(outcome);
    }
}
