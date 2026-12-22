#include "poker/engine/GameEngine.hpp"

#include "poker/engine/CardDealer.hpp"
#include "poker/engine/PhaseTransitions.hpp"
#include "poker/engine/PotManager.hpp"
#include "poker/evaluation/ShowdownEvaluator.hpp"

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
          layout_(VariantLayout::forVariant(config_.variant)),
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
        if (config.variant == domain::GameVariant::FiveCardDraw)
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
        const bool late = phase == GamePhase::Turn || phase == GamePhase::River;
        return late ? config_.fixedLimit.bigBet : config_.fixedLimit.smallBet;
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
        if (!CardDealer::dealPrivateCards(deck_, hands, layout_.privateCards))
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

        transitionTo(GamePhase::PreFlop, events);
        betting_.beginPreFlopRound(players_, *positions_, config_.smallBlind, config_.bigBlind,
                                   fixedBetSize(GamePhase::PreFlop));
        roundOpen_ = true;
        events.push_back(GameEvent::publicEvent(ForcedBetPosted{players_[positions_->smallBlind].getId(),
                                                                ForcedBetKind::SmallBlind,
                                                                betting_.roundContribution(positions_->smallBlind)}));
        events.push_back(GameEvent::publicEvent(ForcedBetPosted{players_[positions_->bigBlind].getId(),
                                                                ForcedBetKind::BigBlind,
                                                                betting_.roundContribution(positions_->bigBlind)}));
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
            if (phase_ == GamePhase::River)
            {
                runShowdown(events);
                return;
            }
            dealNextStreet(events);
            // With fewer than two players able to bet there is nobody to bet against:
            // the board simply runs out.
            if (ableToActCount() >= 2)
            {
                betting_.beginPostFlopRound(players_, positions_->dealer, fixedBetSize(phase_));
                roundOpen_ = true;
            }
        }
    }

    void GameEngine::dealNextStreet(Events& events)
    {
        std::size_t count = 0;
        switch (phase_)
        {
        case GamePhase::PreFlop: count = layout_.flopCards; break;
        case GamePhase::Flop:    count = layout_.turnCards; break;
        case GamePhase::Turn:    count = layout_.riverCards; break;
        default: throw std::logic_error("GameEngine: no street follows this phase");
        }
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
                                                                        community_.getCards(), layout_.exactHoleCards);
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
                                  positions_ && positions_->smallBlind == seat,
                                  positions_ && positions_->bigBlind == seat,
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
            view.legalActions = betting_.legalActions(players_, *seat);
        }
        return R::success(std::move(view));
    }
}
