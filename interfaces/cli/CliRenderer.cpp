#include "CliRenderer.hpp"

#include <iomanip>
#include <sstream>

namespace poker::cli
{
    using namespace poker::engine;

    namespace
    {
        std::string cardList(const std::vector<domain::Card>& cards)
        {
            std::string out;
            for (const auto& card : cards)
            {
                if (!out.empty()) { out += ' '; }
                out += card.toString();
            }
            return out.empty() ? "-" : out;
        }

        std::string amount(domain::ChipAmount chips) { return std::to_string(chips.value()); }

        std::string range(domain::ChipAmount low, domain::ChipAmount high)
        {
            return low == high ? amount(low) : amount(low) + "-" + amount(high);
        }

        std::string potName(std::size_t index) { return index == 0 ? "the main pot" : "side pot " + std::to_string(index); }
    }

    CliRenderer::CliRenderer(const PublicGameView& initialView)
    {
        for (const auto& player : initialView.players) { names_[player.id.value()] = player.name; }
    }

    const std::string& CliRenderer::nameOf(domain::PlayerId id) const
    {
        static const std::string unknown = "(unknown player)";
        const auto it = names_.find(id.value());
        return it == names_.end() ? unknown : it->second;
    }

    std::string CliRenderer::tableScreen(const PublicGameView& view) const
    {
        std::ostringstream out;
        out << "=== Hand " << view.handNumber << " - " << phaseName(view.phase) << " ===\n";
        const bool drawGame = view.phase == GamePhase::FirstBettingRound || view.phase == GamePhase::Draw ||
                              view.phase == GamePhase::SecondBettingRound;
        if (!drawGame) { out << "Board: " << cardList(view.communityCards) << "\n"; }   // Draw has no board
        out << "Pot: " << amount(view.pot);
        if (!view.currentBet.isZero()) { out << "   Bet to match: " << amount(view.currentBet); }
        out << "\n\n";

        out << std::left << "   " << std::setw(16) << "Player" << std::right << std::setw(8) << "Chips"
            << std::setw(8) << "Bet" << "  Notes\n";
        for (const auto& player : view.players)
        {
            std::string notes;
            const auto add = [&](const char* text) { notes += notes.empty() ? text : std::string(", ") + text; };
            if (player.isDealer) { add("dealer"); }
            if (player.isSmallBlind) { add("small blind"); }
            if (player.isBigBlind) { add("big blind"); }
            if (player.seatStatus == domain::SeatStatus::Eliminated) { add("out of the game"); }
            else if (player.handStatus == domain::HandStatus::Folded) { add("folded"); }
            else if (player.handStatus == domain::HandStatus::AllIn) { add("all-in"); }

            const bool toAct = view.currentPlayer && *view.currentPlayer == player.id;
            out << (toAct ? " > " : "   ") << std::left << std::setw(16) << player.name << std::right
                << std::setw(8) << amount(player.chips) << std::setw(8)
                << (player.roundBet.isZero() ? "-" : amount(player.roundBet)) << "  " << notes << "\n";
        }
        return out.str();
    }

    std::string CliRenderer::privateSection(const PlayerGameView& view) const
    {
        std::ostringstream out;
        if (view.maxDiscards)
        {
            // Draw: number the cards so they can be named in the 'draw' command.
            out << "Your cards:";
            for (std::size_t i = 0; i < view.holeCards.size(); ++i)
            {
                out << "  " << (i + 1) << ":" << view.holeCards[i].toString();
            }
            out << "\nYou can: draw N N ... (exchange up to " << *view.maxDiscards
                << " cards by position, e.g. 'draw 1 3'); stand (keep all five)\n";
            return out.str();
        }
        out << "Your cards: " << cardList(view.holeCards) << "\n";
        if (!view.legalActions) { return out.str(); }

        const LegalActions& legal = *view.legalActions;
        std::vector<std::string> options;
        if (legal.canFold) { options.push_back("fold"); }
        if (legal.canCheck) { options.push_back("check"); }
        if (legal.canCall) { options.push_back("call " + amount(legal.callAmount)); }
        if (legal.canBet) { options.push_back("bet " + range(legal.minBet, legal.maxBet)); }
        if (legal.canRaise) { options.push_back("raise " + range(legal.minRaiseTo, legal.maxRaiseTo) + " (raise TO this total)"); }
        if (legal.canAllIn) { options.push_back("allin (" + amount(legal.allInTotal) + " total)"); }

        out << "You can: ";
        for (std::size_t i = 0; i < options.size(); ++i) { out << (i ? "; " : "") << options[i]; }
        out << "\n";
        return out.str();
    }

    std::vector<std::string> CliRenderer::narrate(const GameEngine::Events& events) const
    {
        std::vector<std::string> lines;
        std::string street = "Board";
        for (const GameEvent& event : events)
        {
            if (!event.isPublic()) { continue; }
            const auto& data = event.data;

            if (const auto* e = std::get_if<HandStarted>(&data))
            {
                lines.push_back("Hand " + std::to_string(e->handNumber) + " starts. Dealer: " + nameOf(e->dealer) + ".");
            }
            if (const auto* e = std::get_if<ForcedBetPosted>(&data))
            {
                const char* what = e->kind == ForcedBetKind::Ante ? "posts the ante"
                                   : e->kind == ForcedBetKind::SmallBlind ? "posts the small blind"
                                                                          : "posts the big blind";
                lines.push_back(nameOf(e->player) + " " + what + " (" + amount(e->amount) + ").");
            }
            if (const auto* e = std::get_if<PlayerDrew>(&data))
            {
                lines.push_back(e->count == 0 ? nameOf(e->player) + " stands pat."
                                              : nameOf(e->player) + " draws " + std::to_string(e->count) +
                                                    (e->count == 1 ? " card." : " cards."));
            }
            if (const auto* e = std::get_if<PhaseChanged>(&data))
            {
                if (e->to == GamePhase::Draw) { lines.push_back("--- The draw ---"); }
                if (e->to == GamePhase::Flop) { street = "Flop"; }
                else if (e->to == GamePhase::Turn) { street = "Turn"; }
                else if (e->to == GamePhase::River) { street = "River"; }
            }
            if (const auto* e = std::get_if<CommunityCardsRevealed>(&data))
            {
                lines.push_back(street + ": " + cardList(e->cards));
            }
            if (const auto* e = std::get_if<PlayerActed>(&data))
            {
                const std::string& who = nameOf(e->player);
                std::string text;
                if (std::holds_alternative<Fold>(e->action)) { text = who + " folds."; }
                else if (std::holds_alternative<Check>(e->action)) { text = who + " checks."; }
                else if (std::holds_alternative<Call>(e->action)) { text = who + " calls " + amount(e->committed) + "."; }
                else if (const auto* bet = std::get_if<Bet>(&e->action)) { text = who + " bets " + amount(bet->amount) + "."; }
                else if (const auto* raise = std::get_if<Raise>(&e->action)) { text = who + " raises to " + amount(raise->raiseTo) + "."; }
                else { text = who + " goes all-in (" + amount(e->committed) + " more)."; }
                if (e->allIn && !std::holds_alternative<AllIn>(e->action)) { text += " (all-in)"; }
                lines.push_back(std::move(text));
            }
            if (const auto* e = std::get_if<ShowdownStarted>(&data))
            {
                lines.push_back("Showdown:");
                for (const auto& hand : e->hands)
                {
                    lines.push_back("  " + nameOf(hand.player) + " shows " + cardList(hand.cards) + " - " + hand.handName);
                }
            }
            if (const auto* e = std::get_if<HandEndedWithoutShowdown>(&data))
            {
                lines.push_back("Everyone else folded. " + nameOf(e->winner) + " takes the pot.");
            }
            if (const auto* e = std::get_if<UncalledBetReturned>(&data))
            {
                lines.push_back(amount(e->amount) + " uncalled chips returned to " + nameOf(e->player) + ".");
            }
            if (const auto* e = std::get_if<PotAwarded>(&data))
            {
                lines.push_back(nameOf(e->player) + " wins " + amount(e->amount) + " from " + potName(e->potIndex) + ".");
            }
            if (const auto* e = std::get_if<PlayerEliminated>(&data))
            {
                lines.push_back(nameOf(e->player) + " is out of chips and eliminated.");
            }
        }
        return lines;
    }

    std::string CliRenderer::standings(const PublicGameView& view) const
    {
        std::ostringstream out;
        out << "Chip counts:\n";
        for (const auto& player : view.players)
        {
            out << "  " << std::left << std::setw(16) << player.name << std::right << std::setw(8) << amount(player.chips)
                << (player.seatStatus == domain::SeatStatus::Eliminated ? "  (eliminated)" : "") << "\n";
        }
        return out.str();
    }

    std::string CliRenderer::describe(ActionError error)
    {
        switch (error)
        {
        case ActionError::NoActiveRound:      return "There is no betting round in progress.";
        case ActionError::UnknownPlayer:      return "That player is not at this table.";
        case ActionError::InvalidSeat:        return "That seat is not in this hand.";
        case ActionError::PlayerCannotAct:    return "You cannot act in this hand.";
        case ActionError::NotPlayersTurn:     return "It is not your turn.";
        case ActionError::CannotCheck:        return "You cannot check: there is a bet to match. Call or fold.";
        case ActionError::NothingToCall:      return "There is nothing to call. Check instead.";
        case ActionError::BetNotAllowed:      return "Someone has already bet. Use 'raise' to raise.";
        case ActionError::NothingToRaise:     return "No one has bet yet. Use 'bet' to open the betting.";
        case ActionError::InvalidAmount:      return "That amount does not make sense. A raise must be more than the current bet.";
        case ActionError::InsufficientChips:  return "You do not have enough chips for that.";
        case ActionError::BelowMinimum:       return "That is below the minimum. See the range in 'You can'.";
        case ActionError::AboveMaximum:       return "That is above the maximum allowed. See the range in 'You can'.";
        case ActionError::BettingNotReopened: return "You cannot raise: the last raise was too small to reopen the betting. Call or fold.";
        case ActionError::RaiseCapReached:    return "The raise limit for this round has been reached. Call or fold.";
        }
        return "That action is not allowed.";
    }

    std::string CliRenderer::describe(DrawError error)
    {
        switch (error)
        {
        case DrawError::NoDrawInProgress: return "There is no draw in progress.";
        case DrawError::UnknownPlayer:    return "That player is not at this table.";
        case DrawError::NotPlayersTurn:   return "It is not your turn to draw.";
        case DrawError::TooManyDiscards:  return "That is more cards than you may exchange.";
        case DrawError::CardNotInHand:    return "That card is not in your hand.";
        case DrawError::DuplicateDiscard: return "You named the same card twice.";
        }
        return "That exchange is not allowed.";
    }

    std::string CliRenderer::commandHelp()
    {
        return "Commands:\n"
               "  fold (f)        give up the hand\n"
               "  check (x)       pass when there is nothing to match\n"
               "  call (c)        match the current bet\n"
               "  bet N (b N)     open the betting with N chips\n"
               "  raise N (r N)   raise TO a total of N chips\n"
               "  allin (a)       put in all your chips\n"
               "  draw N N (d)    Five-Card Draw: exchange the cards at those positions, e.g. 'draw 1 3'\n"
               "  stand (s)       Five-Card Draw: keep all five cards\n"
               "  history [N]     what happened in this hand, or in hand N\n"
               "  help (?)        show this list\n"
               "  quit (q)        end the game\n";
    }
}
