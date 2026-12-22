#include "poker/engine/GameEngine.hpp"

#include "poker/engine/CardDealer.hpp"
#include "poker/engine/PhaseTransitions.hpp"
#include "poker/engine/TurnManager.hpp"

#include <algorithm>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace poker::engine
{
    using domain::Card;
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
            players.emplace_back(registration.id, std::move(registration.name), registration.type,
                                 config.startingChips);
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
            // Freezeout: only seated players with chips take part. Players who run
            // out of chips will be marked Eliminated when settlement exists (Phase 5).
            mask[seat] = players_[seat].getSeatStatus() == SeatStatus::Seated &&
                         !players_[seat].getChipBalance().isZero();
        }
        return mask;
    }

    SeatMask GameEngine::canActMask() const
    {
        SeatMask mask(players_.size(), false);
        for (std::size_t seat = 0; seat < players_.size(); ++seat)
        {
            mask[seat] = inHand_[seat] && players_[seat].isActive();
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

    void GameEngine::transitionTo(GamePhase next, Events& events)
    {
        if (!PhaseTransitions::isValidTransition(config_.variant, phase_, next))
        {
            throw std::logic_error("GameEngine: invalid phase transition");   // a bug, never user input
        }
        events.push_back(GameEvent::publicEvent(PhaseChanged{phase_, next}));
        phase_ = next;
    }

    void GameEngine::openBetting(std::optional<std::size_t> firstActor, Events& events)
    {
        currentSeat_ = firstActor;
        if (firstActor)
        {
            events.push_back(GameEvent::publicEvent(PlayerToAct{players_[*firstActor].getId()}));
        }
    }

    bool GameEngine::isSessionOver() const
    {
        return countSeats(playingMask()) < 2;
    }

    std::optional<PlayerId> GameEngine::currentPlayer() const
    {
        if (!currentSeat_)
        {
            return std::nullopt;
        }
        return players_[*currentSeat_].getId();
    }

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

        // Deal one card at a time, starting left of the dealer and ending with the dealer.
        std::vector<std::size_t> dealOrder;
        std::size_t seat = positions_->dealer;
        for (std::size_t i = 0; i < countSeats(playing); ++i)
        {
            seat = *nextSeatAfter(playing, seat);
            dealOrder.push_back(seat);
        }
        std::vector<domain::Hand*> hands;
        for (const std::size_t s : dealOrder)
        {
            hands.push_back(&players_[s].mutableHand());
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
        openBetting(TurnManager::firstToActPreFlop(canActMask(), *positions_), events);
        return R::success(std::move(events));
    }

    common::Result<GameEngine::Events, EngineError> GameEngine::processAction(const PlayerAction& action)
    {
        using R = Res<Events>;
        if (!PhaseTransitions::isBettingPhase(phase_))
        {
            return R::failure(EngineError::InvalidPhase);
        }
        const auto seat = seatOf(action.playerId);
        if (!seat)
        {
            return R::failure(EngineError::UnknownPlayer);
        }
        if (!canActMask()[*seat])
        {
            return R::failure(EngineError::PlayerCannotAct);
        }
        if (currentSeat_ != seat)
        {
            return R::failure(EngineError::NotPlayersTurn);
        }
        if (!std::holds_alternative<Fold>(action.action))
        {
            return R::failure(EngineError::UnsupportedAction);
        }

        Events events;
        if (!players_[*seat].setHandStatus(HandStatus::Folded))
        {
            return R::failure(EngineError::InternalError);
        }
        events.push_back(GameEvent::publicEvent(PlayerFolded{action.playerId}));

        if (contenderCount() == 1)
        {
            PlayerId winner = action.playerId;
            for (std::size_t s = 0; s < players_.size(); ++s)
            {
                if (inHand_[s] && !players_[s].isFolded())
                {
                    winner = players_[s].getId();
                }
            }
            endedWithoutShowdown_ = true;
            currentSeat_ = std::nullopt;
            events.push_back(GameEvent::publicEvent(HandEndedWithoutShowdown{winner}));
            transitionTo(GamePhase::Settlement, events);
        }
        else
        {
            openBetting(TurnManager::nextToAct(canActMask(), *seat), events);
        }
        return R::success(std::move(events));
    }

    common::Result<GameEngine::Events, EngineError> GameEngine::advancePhase()
    {
        using R = Res<Events>;
        const bool advanceable = PhaseTransitions::isBettingPhase(phase_) || phase_ == GamePhase::Showdown ||
                                 phase_ == GamePhase::Settlement;
        if (!advanceable)
        {
            return R::failure(EngineError::InvalidPhase);
        }
        const auto next = PhaseTransitions::nextPhase(config_.variant, phase_);
        if (!next)
        {
            return R::failure(EngineError::InternalError);
        }

        std::size_t newCommunityCards = 0;
        switch (phase_)
        {
        case GamePhase::PreFlop: newCommunityCards = layout_.flopCards; break;
        case GamePhase::Flop:    newCommunityCards = layout_.turnCards; break;
        case GamePhase::Turn:    newCommunityCards = layout_.riverCards; break;
        default: break;
        }

        Events events;
        if (newCommunityCards > 0)
        {
            const std::size_t before = community_.size();
            if (!CardDealer::dealCommunityCards(deck_, community_, newCommunityCards))
            {
                return R::failure(EngineError::InternalError);
            }
            transitionTo(*next, events);
            events.push_back(GameEvent::publicEvent(CommunityCardsRevealed{
                std::vector<Card>(community_.getCards().begin() + static_cast<std::ptrdiff_t>(before),
                                  community_.getCards().end())}));
            openBetting(TurnManager::firstToActPostFlop(canActMask(), positions_->dealer), events);
            return R::success(std::move(events));
        }

        const GamePhase from = phase_;
        transitionTo(*next, events);
        currentSeat_ = std::nullopt;
        if (*next == GamePhase::Showdown)
        {
            ShowdownStarted showdown;
            for (std::size_t s = 0; s < players_.size(); ++s)
            {
                if (inHand_[s] && !players_[s].isFolded())
                {
                    showdown.hands.push_back(RevealedHand{players_[s].getId(), copyCards(players_[s].getHand())});
                }
            }
            events.push_back(GameEvent::publicEvent(std::move(showdown)));
        }
        else if (from == GamePhase::Settlement)
        {
            events.push_back(GameEvent::publicEvent(HandCompleted{handNumber_}));
        }
        return R::success(std::move(events));
    }

    PublicGameView GameEngine::publicView() const
    {
        const bool handsRevealed = !endedWithoutShowdown_ && (phase_ == GamePhase::Showdown ||
                                                              phase_ == GamePhase::Settlement ||
                                                              phase_ == GamePhase::Completed);
        PublicGameView view{handNumber_, phase_, copyCards(community_), {}, currentPlayer()};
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
                                  positions_ && positions_->bigBlind == seat};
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
        return R::success(PlayerGameView{publicView(), viewer, copyCards(players_[*seat].getHand())});
    }
}
