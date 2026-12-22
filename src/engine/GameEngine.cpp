#include "poker/engine/GameEngine.hpp"

#include "poker/engine/CardDealer.hpp"
#include "poker/engine/PhaseTransitions.hpp"
#include "poker/engine/PotManager.hpp"
#include "poker/evaluation/ShowdownEvaluator.hpp"
#include "poker/rules/IGameRules.hpp"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace poker::engine
{
    using domain::Card;
    using domain::ChipAmount;
    using domain::HandStatus;
    using domain::Player;
    using domain::PlayerId;
    using domain::SeatStatus;

    template <typename T>
    using Res = common::Result<T, EngineError>;

    namespace
    {
        constexpr std::size_t COMMUNITY_CAPACITY = 5;

        std::vector<Card> copyCards(const domain::Hand& hand)
        {
            return hand.getCards();
        }
    }

    GameEngine::GameEngine(domain::GameConfig config, std::vector<Player> players,
                           std::unique_ptr<common::IRandomProvider> random)
        : config_(std::move(config)),
          rules_(rules::makeRules(config_.variant)),
          players_(std::move(players)),
          random_(std::move(random)),
          dealerManager_(players_.size()),
          betting_(BettingRules::fromConfig(config_), players_.size()),
          community_(COMMUNITY_CAPACITY),
          inHand_(players_.size(), false)
    {
    }

    common::Result<GameEngine, EngineError> GameEngine::create(domain::GameConfig config,
                                                               std::vector<PlayerRegistration> registrations,
                                                               std::unique_ptr<common::IRandomProvider> random)
    {
        using R = Res<GameEngine>;
        if (!config.validate())
        {
            return R::failure(EngineError::InvalidConfig);
        }
        if (rules::makeRules(config.variant) == nullptr)
        {
            return R::failure(EngineError::UnsupportedVariant);
        }
        if (random == nullptr)
        {
            return R::failure(EngineError::InternalError);
        }
        if (registrations.size() < config.minPlayers || registrations.size() > config.maxPlayers)
        {
            return R::failure(EngineError::InvalidPlayerCount);
        }
        if (config.dealerStartingSeat >= registrations.size())
        {
            return R::failure(EngineError::InvalidDealerSeat);
        }

        std::unordered_set<PlayerId> seen;
        std::vector<Player> players;
        players.reserve(registrations.size());
        for (PlayerRegistration& registration : registrations)
        {
            if (registration.name.empty())
            {
                return R::failure(EngineError::InvalidPlayerName);
            }
            if (!seen.insert(registration.id).second)
            {
                return R::failure(EngineError::DuplicatePlayerId);
            }
            const ChipAmount buyIn = registration.startingChips.value_or(config.startingChips);
            if (buyIn.isZero())
            {
                return R::failure(EngineError::InvalidStartingChips);
            }
            players.emplace_back(registration.id, std::move(registration.name), registration.type, buyIn);
        }

        return R::success(GameEngine(std::move(config), std::move(players), std::move(random)));
    }

    std::optional<std::size_t> GameEngine::seatOf(PlayerId id) const
    {
        for (std::size_t seat = 0; seat < players_.size(); ++seat)
        {
            if (players_[seat].getId() == id)
            {
                return seat;
            }
        }
        return std::nullopt;
    }

    SeatMask GameEngine::playingMask() const
    {
        SeatMask mask(players_.size(), false);
        for (std::size_t seat = 0; seat < players_.size(); ++seat)
        {
            // Freezeout: only seated players with chips take part (DECISIONS.md D-07).
            mask[seat] = players_[seat].getSeatStatus() == SeatStatus::Seated &&
                         !players_[seat].getChipBalance().isZero();
        }
        return mask;
    }

    std::size_t GameEngine::contenderCount() const
    {
        std::size_t count = 0;
        for (std::size_t seat = 0; seat < players_.size(); ++seat)
        {
            if (inHand_[seat] && !players_[seat].isFolded())
            {
                ++count;
            }
        }
        return count;
    }

    std::size_t GameEngine::ableToActCount() const
    {
        std::size_t count = 0;
        for (std::size_t seat = 0; seat < players_.size(); ++seat)
        {
            if (inHand_[seat] && players_[seat].isActive())
            {
                ++count;
            }
        }
        return count;
    }

    ChipAmount GameEngine::fixedBetSize(GamePhase phase) const
    {
        return rules_->fixedBetSize(phase, config_.fixedLimit);
    }

    void GameEngine::transitionTo(GamePhase next, Events& events)
    {
        if (!PhaseTransitions::isValidTransition(config_.variant, phase_, next))
        {
            throw std::logic_error("GameEngine: invalid phase transition");   // a bug, never user input
        }
        events.push_back(GameEvent::publicEvent(PhaseChanged{phase_, next}));
        phase_ = next;
    }

    bool GameEngine::isSessionOver() const
    {
        return countSeats(playingMask()) < 2;
    }

    std::optional<PlayerId> GameEngine::currentPlayer() const
    {
        if (phase_ == GamePhase::Draw)
        {
            if (drawQueue_.empty())
            {
                return std::nullopt;
            }
            return players_[drawQueue_.front()].getId();
        }
        if (!roundOpen_ || !PhaseTransitions::isBettingPhase(phase_))
        {
            return std::nullopt;
        }
        const auto seat = betting_.currentActor();
        if (!seat)
        {
            return std::nullopt;
        }
        return players_[*seat].getId();
    }

    // ------------------------------------------------------------------ starting a hand

    common::Result<GameEngine::Events, EngineError> GameEngine::startHand()
    {
        using R = Res<Events>;
        if (phase_ != GamePhase::Waiting && phase_ != GamePhase::Completed)
        {
            return R::failure(EngineError::InvalidPhase);
        }

        const SeatMask playing = playingMask();
        if (countSeats(playing) < 2)
        {
            return R::failure(EngineError::SessionOver);
        }

        const auto dealer = handNumber_ == 0 ? dealerManager_.assignDealer(playing, config_.dealerStartingSeat)
                                             : dealerManager_.rotateDealer(playing);
        const auto blinds = dealerManager_.blindPositions(playing);
        if (!dealer || !blinds)
        {
            return R::failure(EngineError::InternalError);
        }

        // From here on the hand is committed.
        ++handNumber_;
        positions_ = blinds.value();
        inHand_ = playing;
        endedWithoutShowdown_ = false;
        handSettled_ = false;
        roundOpen_ = false;
        community_.clear();
        drawQueue_.clear();
        muck_.clear();
        for (Player& player : players_)
        {
            player.resetForNewHand();
        }
        deck_ = domain::Deck();
        deck_.shuffle(*random_);

        Events events;
        events.push_back(GameEvent::publicEvent(HandStarted{handNumber_, players_[positions_->dealer].getId(),
                                                            players_[positions_->smallBlind].getId(),
                                                            players_[positions_->bigBlind].getId()}));
        transitionTo(GamePhase::Starting, events);
        transitionTo(GamePhase::Dealing, events);

        betting_.beginHand(players_, inHand_, config_.ante);
        for (std::size_t seat = 0; seat < players_.size(); ++seat)
        {
            if (inHand_[seat] && !betting_.handContribution(seat).isZero())
            {
                events.push_back(GameEvent::publicEvent(
                    ForcedBetPosted{players_[seat].getId(), ForcedBetKind::Ante, betting_.handContribution(seat)}));
            }
        }

        // Deal one card at a time, starting left of the dealer and ending with the dealer.
        std::vector<domain::Hand*> hands;
        std::size_t seat = positions_->dealer;
        for (std::size_t i = 0; i < countSeats(playing); ++i)
        {
            seat = *nextSeatAfter(playing, seat);
            hands.push_back(&players_[seat].mutableHand());
        }
        if (!CardDealer::dealPrivateCards(deck_, hands, rules_->privateCardCount()))
        {
            throw std::logic_error("GameEngine: dealing failed for a validated configuration");
        }
        for (std::size_t s = 0; s < players_.size(); ++s)
        {
            if (inHand_[s])
            {
                events.push_back(GameEvent::privateEvent(
                    players_[s].getId(), PrivateCardsDealt{players_[s].getId(), copyCards(players_[s].getHand())}));
            }
        }

        transitionTo(rules_->firstBettingPhase(), events);
        if (rules_->usesBlinds())
        {
            betting_.beginPreFlopRound(players_, *positions_, config_.smallBlind, config_.bigBlind,
                                       fixedBetSize(phase_));
            roundOpen_ = true;
            events.push_back(GameEvent::publicEvent(
                ForcedBetPosted{players_[positions_->smallBlind].getId(), ForcedBetKind::SmallBlind,
                                betting_.roundContribution(positions_->smallBlind)}));
            events.push_back(GameEvent::publicEvent(
                ForcedBetPosted{players_[positions_->bigBlind].getId(), ForcedBetKind::BigBlind,
                                betting_.roundContribution(positions_->bigBlind)}));
        }
        else if (ableToActCount() >= 2)
        {
            beginBettingRound(events);   // antes only: first to act is left of the dealer
        }
        continueHand(events);
        return R::success(std::move(events));
    }

    // ------------------------------------------------------------------ actions

    common::Result<GameEngine::Events, ActionError> GameEngine::processAction(const PlayerAction& action)
    {
        using R = common::Result<Events, ActionError>;
        if (!PhaseTransitions::isBettingPhase(phase_) || !roundOpen_)
        {
            return R::failure(ActionError::NoActiveRound);
        }
        const auto seat = seatOf(action.playerId);
        if (!seat)
        {
            return R::failure(ActionError::UnknownPlayer);
        }

        const auto outcome = betting_.apply(players_, *seat, action.action);
        if (!outcome)
        {
            return R::failure(outcome.error());
        }

        Events events;
        events.push_back(GameEvent::publicEvent(
            PlayerActed{action.playerId, action.action, outcome.value().committed, outcome.value().wentAllIn}));
        continueHand(events);
        return R::success(std::move(events));
    }

    // ------------------------------------------------------------------ hand progression

    void GameEngine::beginBettingRound(Events&)
    {
        betting_.beginPostFlopRound(players_, positions_->dealer, fixedBetSize(phase_));
        roundOpen_ = true;
    }

    void GameEngine::continueHand(Events& events)
    {
        for (;;)
        {
            if (contenderCount() == 1)
            {
                endWithoutShowdown(events);
                return;
            }
            if (roundOpen_)
            {
                if (const auto actor = betting_.currentActor())
                {
                    events.push_back(GameEvent::publicEvent(PlayerToAct{players_[*actor].getId()}));
                    return;
                }
                roundOpen_ = false;   // every player who had to respond has
            }
            if (phase_ == GamePhase::Draw)
            {
                if (!drawQueue_.empty())
                {
                    events.push_back(GameEvent::publicEvent(PlayerToAct{players_[drawQueue_.front()].getId()}));
                    return;
                }
                const auto next = PhaseTransitions::nextPhase(config_.variant, phase_);
                if (!next)
                {
                    throw std::logic_error("GameEngine: no phase follows the draw");
                }
                transitionTo(*next, events);
                if (ableToActCount() >= 2)
                {
                    beginBettingRound(events);
                }
                continue;
            }

            const auto plan = rules_->planAfter(phase_);
            if (!plan)
            {
                throw std::logic_error("GameEngine: a betting phase without a follow-up");
            }
            switch (plan->step)
            {
            case rules::StreetStep::Showdown:
                runShowdown(events);
                return;
            case rules::StreetStep::Draw:
                beginDraw(events);
                continue;
            case rules::StreetStep::DealCommunityCards:
                dealNextStreet(plan->communityCards, events);
                // With fewer than two players able to bet there is nobody to bet against:
                // the board simply runs out.
                if (ableToActCount() >= 2)
                {
                    beginBettingRound(events);
                }
                continue;
            }
        }
    }

    void GameEngine::dealNextStreet(std::size_t count, Events& events)
    {
        const auto next = PhaseTransitions::nextPhase(config_.variant, phase_);
        const std::size_t before = community_.size();
        if (!next || !CardDealer::dealCommunityCards(deck_, community_, count))
        {
            throw std::logic_error("GameEngine: dealing a street failed for a validated configuration");
        }
        transitionTo(*next, events);
        const auto& board = community_.getCards();
        events.push_back(GameEvent::publicEvent(CommunityCardsRevealed{
            std::vector<Card>(board.begin() + static_cast<std::ptrdiff_t>(before), board.end())}));
    }

    // ------------------------------------------------------------------ the draw

    void GameEngine::beginDraw(Events& events)
    {
        transitionTo(GamePhase::Draw, events);
        // Everyone still in the hand draws, including all-in players, starting left of the dealer.
        const std::size_t n = players_.size();
        drawQueue_.clear();
        for (std::size_t offset = 1; offset <= n; ++offset)
        {
            const std::size_t seat = (positions_->dealer + offset) % n;
            if (inHand_[seat] && !players_[seat].isFolded())
            {
                drawQueue_.push_back(seat);
            }
        }
    }

    common::Result<GameEngine::Events, DrawError> GameEngine::processDraw(PlayerId player,
                                                                         const std::vector<Card>& discards)
    {
        using R = common::Result<Events, DrawError>;
        if (phase_ != GamePhase::Draw || drawQueue_.empty())
        {
            return R::failure(DrawError::NoDrawInProgress);
        }
        const auto seat = seatOf(player);
        if (!seat)
        {
            return R::failure(DrawError::UnknownPlayer);
        }
        if (*seat != drawQueue_.front())
        {
            return R::failure(DrawError::NotPlayersTurn);
        }
        if (discards.size() > config_.maxDrawCards)
        {
            return R::failure(DrawError::TooManyDiscards);
        }
        const Player& drawer = players_[*seat];
        for (std::size_t i = 0; i < discards.size(); ++i)
        {
            if (!drawer.getHand().contains(discards[i]))
            {
                return R::failure(DrawError::CardNotInHand);
            }
            for (std::size_t j = i + 1; j < discards.size(); ++j)
            {
                if (discards[i] == discards[j])
                {
                    return R::failure(DrawError::DuplicateDiscard);
                }
            }
        }

        // Valid. The stock and the muck always hold at least 52 - 5 * players >= 7 cards before this
        // player discards, and at most five are replaced, so the replacements cannot run out.
        Events events;
        domain::Hand& hand = players_[*seat].mutableHand();
        std::vector<Card> received;
        if (deck_.remainingCards() < discards.size())
        {
            // D-08: shuffle the muck back in, behind the cards still in the stock.
            if (!deck_.returnToStock(muck_, *random_))
            {
                throw std::logic_error("GameEngine: the muck could not be returned to the stock");
            }
            muck_.clear();
        }
        for (const Card& card : discards)
        {
            if (!hand.removeCard(card))
            {
                throw std::logic_error("GameEngine: a validated discard could not be removed");
            }
        }
        for (std::size_t i = 0; i < discards.size(); ++i)
        {
            const auto replacement = deck_.drawCard();
            if (!replacement || !hand.addCard(replacement.value()))
            {
                throw std::logic_error("GameEngine: a replacement card could not be dealt");
            }
            received.push_back(replacement.value());
        }
        muck_.insert(muck_.end(), discards.begin(), discards.end());   // after drawing: you never redraw your own discards

        drawQueue_.erase(drawQueue_.begin());
        events.push_back(GameEvent::publicEvent(PlayerDrew{player, discards.size()}));
        if (!received.empty())
        {
            events.push_back(GameEvent::privateEvent(player, DrawCardsReceived{player, std::move(received)}));
        }
        continueHand(events);
        return R::success(std::move(events));
    }

    void GameEngine::runShowdown(Events& events)
    {
        transitionTo(GamePhase::Showdown, events);

        std::vector<std::optional<evaluation::HandEvaluationResult>> strengths(players_.size());
        ShowdownStarted showdown;
        for (std::size_t seat = 0; seat < players_.size(); ++seat)
        {
            if (!inHand_[seat] || players_[seat].isFolded())
            {
                continue;
            }
            const auto result = evaluation::ShowdownEvaluator::evaluate(players_[seat].getHand().getCards(),
                                                                        community_.getCards(), rules_->showdownHoleCards());
            if (!result)
            {
                throw std::logic_error("GameEngine: a showdown hand could not be evaluated");
            }
            strengths[seat] = result.value();
            showdown.hands.push_back(RevealedHand{players_[seat].getId(), copyCards(players_[seat].getHand()),
                                                  std::string(result.value().displayName())});
        }
        events.push_back(GameEvent::publicEvent(std::move(showdown)));
        settleAndComplete(strengths, events);
    }

    void GameEngine::endWithoutShowdown(Events& events)
    {
        roundOpen_ = false;
        endedWithoutShowdown_ = true;
        for (std::size_t seat = 0; seat < players_.size(); ++seat)
        {
            if (inHand_[seat] && !players_[seat].isFolded())
            {
                events.push_back(GameEvent::publicEvent(HandEndedWithoutShowdown{players_[seat].getId()}));
            }
        }
        settleAndComplete(std::vector<std::optional<evaluation::HandEvaluationResult>>(players_.size()), events);
    }

    void GameEngine::settleAndComplete(const std::vector<std::optional<evaluation::HandEvaluationResult>>& hands,
                                       Events& events)
    {
        const std::size_t n = players_.size();
        const auto folded = std::make_unique<bool[]>(n);
        for (std::size_t seat = 0; seat < n; ++seat)
        {
            folded[seat] = !inHand_[seat] || players_[seat].isFolded();
        }

        const auto contributions = betting_.handContributions();
        auto breakdown = PotManager::calculate(contributions, std::span<const bool>(folded.get(), n));
        if (!breakdown)
        {
            throw std::logic_error("GameEngine: the pot ledger could not be split");
        }
        auto settlement = PotManager::settle(std::move(breakdown).value(), hands, positions_->dealer);
        if (!settlement)
        {
            throw std::logic_error("GameEngine: the pots could not be settled");
        }

        const Settlement& result = settlement.value();
        if (result.breakdown.uncalled)
        {
            events.push_back(GameEvent::publicEvent(UncalledBetReturned{
                players_[result.breakdown.uncalled->seat].getId(), result.breakdown.uncalled->amount}));
        }
        for (const PotAward& award : result.awards)
        {
            events.push_back(GameEvent::publicEvent(PotAwarded{award.potIndex, players_[award.seat].getId(), award.amount}));
        }
        PotManager::pay(players_, result.payouts);
        handSettled_ = true;

        transitionTo(GamePhase::Settlement, events);
        for (std::size_t seat = 0; seat < n; ++seat)
        {
            if (inHand_[seat] && players_[seat].getChipBalance().isZero())
            {
                if (!players_[seat].setSeatStatus(SeatStatus::Eliminated))
                {
                    throw std::logic_error("GameEngine: could not eliminate a busted player");
                }
                events.push_back(GameEvent::publicEvent(PlayerEliminated{players_[seat].getId()}));
            }
        }
        transitionTo(GamePhase::Completed, events);
        events.push_back(GameEvent::publicEvent(HandCompleted{handNumber_}));
    }

    // ------------------------------------------------------------------ views

    PublicGameView GameEngine::publicView() const
    {
        const bool handsRevealed = !endedWithoutShowdown_ && (phase_ == GamePhase::Showdown ||
                                                              phase_ == GamePhase::Settlement ||
                                                              phase_ == GamePhase::Completed);
        PublicGameView view{handNumber_, phase_, copyCards(community_), {}, currentPlayer(), {}, {}};
        view.pot = handSettled_ ? ChipAmount(0) : betting_.totalPot();
        view.currentBet = roundOpen_ ? betting_.currentBet() : ChipAmount(0);
        for (std::size_t seat = 0; seat < players_.size(); ++seat)
        {
            const Player& player = players_[seat];
            PublicPlayerInfo info{player.getId(),
                                  player.getName(),
                                  player.getChipBalance(),
                                  player.getHandStatus(),
                                  player.getSeatStatus(),
                                  player.getHand().size(),
                                  std::nullopt,
                                  positions_ && positions_->dealer == seat,
                                  positions_ && rules_->usesBlinds() && positions_->smallBlind == seat,
                                  positions_ && rules_->usesBlinds() && positions_->bigBlind == seat,
                                  {},
                                  {}};
            if (!handSettled_)
            {
                info.handContribution = betting_.handContribution(seat);
                info.roundBet = betting_.roundContribution(seat);
            }
            if (handsRevealed && inHand_[seat] && !player.isFolded())
            {
                info.revealedCards = copyCards(player.getHand());
            }
            view.players.push_back(std::move(info));
        }
        return view;
    }

    common::Result<PlayerGameView, EngineError> GameEngine::playerView(PlayerId viewer) const
    {
        using R = Res<PlayerGameView>;
        const auto seat = seatOf(viewer);
        if (!seat)
        {
            return R::failure(EngineError::UnknownPlayer);
        }
        PlayerGameView view{publicView(), viewer, copyCards(players_[*seat].getHand()), std::nullopt};
        if (currentPlayer() == viewer)
        {
            if (phase_ == GamePhase::Draw)
            {
                view.maxDiscards = config_.maxDrawCards;
            }
            else
            {
                view.legalActions = betting_.legalActions(players_, *seat);
            }
        }
        return R::success(std::move(view));
    }
}
