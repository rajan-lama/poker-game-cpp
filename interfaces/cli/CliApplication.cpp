#include "CliApplication.hpp"

#include "poker/application/BotPlayer.hpp"

#include <ostream>

namespace poker::cli
{
    using namespace poker::engine;

    CliApplication::CliApplication(GameEngine& engine, IPlayerInput& input, std::ostream& out, bool clearScreen,
                                   std::set<domain::PlayerId> bots,
                                   std::optional<application::BotPolicy> policy)
        : engine_(engine), input_(input), out_(out), clearScreen_(clearScreen), renderer_(engine.publicView()),
          bots_(std::move(bots)), humans_(engine.publicView().players.size() - bots_.size()),
          policy_(std::move(policy))
    {
    }

    void CliApplication::clear()
    {
        if (clearScreen_) { out_ << "\x1b[2J\x1b[H"; }
        else { out_ << "\n----------------------------------------\n"; }
    }

    int CliApplication::run()
    {
        out_ << "Poker - hot-seat table. Pass the device between players when asked.\n"
             << "Type 'help' during your turn to see the commands.\n\n";

        for (;;)
        {
            const auto started = engine_.startHand();
            if (!started)
            {
                out_ << "No further hand can be played.\n";
                break;
            }
            recent_.clear();
            history_.emplace_back();
            remember(started.value());
            lastViewer_.reset();

            if (!playHand())
            {
                out_ << "Game ended. Goodbye.\n";
                return 0;
            }
            showHandResult();

            if (engine_.isSessionOver())
            {
                const auto view = engine_.publicView();
                for (const auto& player : view.players)
                {
                    if (player.seatStatus != domain::SeatStatus::Eliminated)
                    {
                        out_ << "\n*** " << player.name << " wins the game with " << player.chips.value() << " chips! ***\n";
                    }
                }
                break;
            }
            if (!humansRemain())
            {
                out_ << "\nOnly computer players are left. Game over.\n";
                break;
            }
            if (!input_.confirmNextHand())
            {
                out_ << "Game ended. Goodbye.\n";
                return 0;
            }
        }
        return 0;
    }

    bool CliApplication::playHand()
    {
        while (engine_.phase() != GamePhase::Completed)
        {
            const auto actor = engine_.currentPlayer();
            if (!actor)
            {
                out_ << "Internal error: the hand is waiting but nobody is to act.\n";
                return false;
            }
            const bool carriedOn = bots_.contains(*actor) ? takeBotTurn(*actor) : takeTurn(*actor);
            if (!carriedOn) { return false; }
        }
        return true;
    }

    bool CliApplication::takeBotTurn(domain::PlayerId actor)
    {
        const auto view = engine_.playerView(actor);
        if (!view) { return false; }
        const auto move = application::chooseBotMove(view.value(), engine_.config().variant,
                                                     policy_ ? &*policy_ : nullptr);
        if (const auto* draw = std::get_if<application::BotDraw>(&move))
        {
            const auto drawn = engine_.processDraw(actor, draw->discards);
            if (drawn) { remember(drawn.value()); }
            else { out_ << "Internal error: " << CliRenderer::describe(drawn.error()) << "\n"; }
            return static_cast<bool>(drawn);
        }
        const auto result = engine_.processAction({actor, std::get<ActionKind>(move)});
        if (result) { remember(result.value()); }
        else { out_ << "Internal error: " << CliRenderer::describe(result.error()) << "\n"; }
        return static_cast<bool>(result);
    }

    bool CliApplication::humansRemain() const
    {
        for (const auto& player : engine_.publicView().players)
        {
            if (player.seatStatus != domain::SeatStatus::Eliminated && !bots_.contains(player.id)) { return true; }
        }
        return false;
    }

    bool CliApplication::takeTurn(domain::PlayerId actor)
    {
        const std::string& name = renderer_.nameOf(actor);

        // Hide the previous player's screen before the device changes hands.
        if (lastViewer_ != actor && humans_ == 1)
        {
            clear();   // nobody else to hide the cards from
            lastViewer_ = actor;
        }
        else if (lastViewer_ != actor)
        {
            clear();
            out_ << "*** Pass the device to " << name << ". Everyone else look away. ***\n";
            if (!input_.confirmHandover(name)) { return false; }
            clear();
            lastViewer_ = actor;
        }

        const auto playerView = engine_.playerView(actor);
        if (!playerView)
        {
            out_ << "Internal error: no view for " << name << ".\n";
            return false;
        }
        for (const auto& line : recent_) { out_ << line << "\n"; }
        if (!recent_.empty()) { out_ << "\n"; }
        recent_.clear();
        out_ << renderer_.tableScreen(playerView.value().publicView) << "\n" << renderer_.privateSection(playerView.value());

        for (;;)
        {
            const auto line = input_.readCommand(name + "> ");
            if (!line) { return false; }

            const ParsedCommand parsed = parseCommand(*line);
            if (const auto* error = std::get_if<ParseError>(&parsed)) { out_ << error->message << "\n"; continue; }
            if (std::holds_alternative<HelpRequest>(parsed)) { out_ << CliRenderer::commandHelp(); continue; }
            if (std::holds_alternative<QuitRequest>(parsed)) { return false; }
            if (const auto* request = std::get_if<HistoryRequest>(&parsed)) { showHistory(*request); continue; }

            const bool drawing = playerView.value().maxDiscards.has_value();
            if (const auto* exchange = std::get_if<ParsedDraw>(&parsed))
            {
                if (!drawing) { out_ << "There is no draw now. Type 'help' to see your options.\n"; continue; }
                std::vector<domain::Card> discards;
                bool valid = true;
                for (const std::size_t position : exchange->positions)
                {
                    if (position > playerView.value().holeCards.size())
                    {
                        out_ << "There is no card " << position << ". Use the numbers shown next to your cards.\n";
                        valid = false;
                        break;
                    }
                    discards.push_back(playerView.value().holeCards[position - 1]);
                }
                if (!valid) { continue; }
                const auto drawn = engine_.processDraw(actor, discards);
                if (!drawn)
                {
                    out_ << CliRenderer::describe(drawn.error()) << "\n";   // nothing changed; ask again
                    continue;
                }
                remember(drawn.value());
                return true;
            }
            if (drawing) { out_ << "It is time to draw: type 'draw 1 3' to exchange cards, or 'stand'.\n"; continue; }

            const auto& action = std::get<ParsedAction>(parsed).action;
            const auto result = engine_.processAction({actor, action});
            if (!result)
            {
                out_ << CliRenderer::describe(result.error()) << "\n";   // nothing changed; ask again
                continue;
            }
            remember(result.value());
            return true;
        }
    }

    void CliApplication::remember(const GameEngine::Events& events)
    {
        const auto lines = renderer_.narrate(events);
        recent_.insert(recent_.end(), lines.begin(), lines.end());
        history_.back().insert(history_.back().end(), lines.begin(), lines.end());
    }

    void CliApplication::showHistory(const HistoryRequest& request)
    {
        const std::size_t hand = request.hand.value_or(history_.size());
        if (hand > history_.size())
        {
            out_ << "There is no hand " << hand << " yet; this is hand " << history_.size() << ".\n";
            return;
        }
        out_ << "--- Hand " << hand << " ---\n";
        for (const auto& line : history_[hand - 1]) { out_ << line << "\n"; }
    }

    void CliApplication::showHandResult()
    {
        const auto view = engine_.publicView();
        clear();
        out_ << "=== Hand " << view.handNumber << " complete ===\n";
        if (!view.communityCards.empty())
        {
            out_ << "Board:";
            for (const auto& card : view.communityCards) { out_ << ' ' << card.toString(); }
            out_ << "\n";
        }
        for (const auto& line : recent_) { out_ << line << "\n"; }
        recent_.clear();
        out_ << "\n" << renderer_.standings(view) << "\n";
    }
}
