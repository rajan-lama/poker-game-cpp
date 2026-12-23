#include "poker/application/BotPolicy.hpp"

#include "poker/evaluation/ShowdownEvaluator.hpp"

#include <algorithm>
#include <istream>
#include <limits>
#include <ostream>
#include <string>

namespace poker::application
{
    using namespace poker::engine;
    using domain::Card;
    using domain::ChipAmount;
    using domain::GameVariant;
    using domain::Rank;
    using evaluation::HandCategory;

    namespace
    {
        constexpr const char* MAGIC = "poker-bot-policy";
        constexpr int FORMAT = 1;
        /// Recent returns keep this much weight, so values follow opponents that are still changing.
        constexpr double MIN_STEP = 0.002;

        /// 0 (nothing) to 5 (premium): the player's own cards before any board.
        std::size_t startingBucket(const std::vector<Card>& cards)
        {
            int bestPair = 0;
            int kings = 0;
            int tens = 0;
            bool ace = false;
            bool suited = false;
            for (std::size_t i = 0; i < cards.size(); ++i)
            {
                const int rank = static_cast<int>(cards[i].getRank());
                if (cards[i].getRank() >= Rank::King) { ++kings; }
                if (cards[i].getRank() >= Rank::Ten) { ++tens; }
                ace = ace || cards[i].getRank() == Rank::Ace;
                for (std::size_t j = i + 1; j < cards.size(); ++j)
                {
                    if (cards[i].getRank() == cards[j].getRank()) { bestPair = std::max(bestPair, rank); }
                    suited = suited || cards[i].getSuit() == cards[j].getSuit();
                }
            }
            if (bestPair >= static_cast<int>(Rank::Ten)) { return 5; }
            if (kings >= 2 || bestPair >= static_cast<int>(Rank::Seven)) { return 4; }
            if (bestPair > 0 || tens >= 2) { return 3; }
            if (ace) { return 2; }
            return suited ? 1 : 0;
        }

        /// 0 (high card) to 6 (straight or better): the best hand made so far.
        std::size_t madeBucket(const PlayerGameView& view, GameVariant variant)
        {
            const auto& board = view.publicView.communityCards;
            const evaluation::ExactHoleCards exact =
                variant == GameVariant::Omaha ? evaluation::ExactHoleCards{2} : std::nullopt;
            const auto best = evaluation::ShowdownEvaluator::evaluate(view.holeCards, board, exact);
            if (!best) { return 0; }
            const HandCategory category = best.value().getCategory();
            const Rank first = best.value().getComparisonRanks().front();
            if (category >= HandCategory::Straight) { return 6; }
            if (category == HandCategory::ThreeOfAKind) { return 5; }
            if (category == HandCategory::TwoPair) { return 4; }
            if (variant == GameVariant::FiveCardDraw)
            {
                if (category == HandCategory::OnePair) { return first >= Rank::Jack ? 3U : 2U; }
                return first == Rank::Ace ? 1U : 0U;
            }
            if (category != HandCategory::OnePair) { return 0; }
            // A pair that lies on the board belongs to everyone; one at or above the top board card is strong.
            Rank top = Rank::Two;
            std::size_t onBoard = 0;
            for (const Card& card : board)
            {
                top = std::max(top, card.getRank());
                if (card.getRank() == first) { ++onBoard; }
            }
            if (onBoard >= 2) { return 1; }
            return first >= top ? 3U : 2U;
        }

        std::size_t stageOf(const PublicGameView& view)
        {
            switch (view.phase)
            {
            case GamePhase::Flop:
            case GamePhase::SecondBettingRound: return 1;
            case GamePhase::Turn:               return 2;
            case GamePhase::River:              return 3;
            default:                            return 0;
            }
        }
    }

    std::size_t BotPolicy::stateOf(const PlayerGameView& view, GameVariant variant)
    {
        const PublicGameView& table = view.publicView;
        const bool beforeBoard = variant != GameVariant::FiveCardDraw && table.communityCards.empty();
        const std::size_t strength = beforeBoard ? startingBucket(view.holeCards) : madeBucket(view, variant);

        std::size_t opponents = 0;
        bool committed = false;
        for (const auto& player : table.players)
        {
            if (player.id == view.viewer) { committed = player.roundBet > ChipAmount(0); }
            else if (player.seatStatus == domain::SeatStatus::Seated && player.handStatus != domain::HandStatus::Folded &&
                     player.cardCount > 0)
            {
                ++opponents;
            }
        }
        const std::int64_t price = view.legalActions ? view.legalActions->callAmount.value() : 0;
        const std::int64_t pot = table.pot.value();
        const std::size_t cost = price == 0 ? 0 : price * 4 <= pot ? 1 : price * 2 <= pot ? 2 : 3;

        std::size_t state = stageOf(table);
        state = state * 7 + strength;
        state = state * 4 + cost;
        state = state * 2 + (committed ? 1 : 0);
        return state * 2 + (opponents > 1 ? 1 : 0);
    }

    std::optional<ActionKind> BotPolicy::actionFor(Choice choice, const PlayerGameView& view)
    {
        if (!view.legalActions) { return std::nullopt; }
        const LegalActions& legal = *view.legalActions;
        switch (choice)
        {
        case Choice::CheckOrFold:
            return legal.canCheck ? ActionKind{Check{}} : ActionKind{Fold{}};
        case Choice::Call:
            if (legal.canCall) { return ActionKind{Call{}}; }
            return std::nullopt;
        case Choice::RaiseSmall:
            if (legal.canBet) { return ActionKind{Bet{legal.minBet}}; }
            if (legal.canRaise) { return ActionKind{Raise{legal.minRaiseTo}}; }
            return std::nullopt;
        case Choice::RaiseBig:
        {
            // About the size of the pot, within the limits. Absent when that is the same as the small one.
            const std::int64_t pot = view.publicView.pot.value();
            if (legal.canBet)
            {
                const std::int64_t amount = std::clamp(pot, legal.minBet.value(), legal.maxBet.value());
                if (amount > legal.minBet.value()) { return ActionKind{Bet{ChipAmount(amount)}}; }
            }
            if (legal.canRaise)
            {
                const std::int64_t amount = std::clamp(view.publicView.currentBet.value() + pot,
                                                       legal.minRaiseTo.value(), legal.maxRaiseTo.value());
                if (amount > legal.minRaiseTo.value()) { return ActionKind{Raise{ChipAmount(amount)}}; }
            }
            return std::nullopt;
        }
        }
        return std::nullopt;
    }

    std::optional<ActionKind> BotPolicy::bestAction(const PlayerGameView& view, GameVariant variant) const
    {
        if (!view.legalActions) { return std::nullopt; }
        const std::size_t state = stateOf(view, variant);
        std::optional<ActionKind> best;
        double bestValue = -std::numeric_limits<double>::infinity();
        for (std::size_t i = 0; i < CHOICES; ++i)
        {
            const Cell& cell = table_[state][i];
            if (cell.visits < MIN_VISITS || cell.value <= bestValue) { continue; }
            if (auto action = actionFor(static_cast<Choice>(i), view))
            {
                best = action;
                bestValue = cell.value;
            }
        }
        return best;
    }

    double BotPolicy::value(std::size_t state, Choice choice) const
    {
        return table_.at(state).at(static_cast<std::size_t>(choice)).value;
    }

    std::uint32_t BotPolicy::visits(std::size_t state, Choice choice) const
    {
        return table_.at(state).at(static_cast<std::size_t>(choice)).visits;
    }

    void BotPolicy::learn(std::size_t state, Choice choice, double reward)
    {
        Cell& cell = table_.at(state).at(static_cast<std::size_t>(choice));
        if (cell.visits < std::numeric_limits<std::uint32_t>::max()) { ++cell.visits; }
        const double step = std::max(1.0 / cell.visits, MIN_STEP);
        cell.value += step * (reward - cell.value);
    }

    void BotPolicy::save(std::ostream& out, GameVariant variant) const
    {
        out << MAGIC << ' ' << FORMAT << ' ' << static_cast<int>(variant) << ' ' << STATES << '\n';
        out.precision(17);
        for (const auto& row : table_)
        {
            for (const Cell& cell : row) { out << cell.value << ' ' << cell.visits << ' '; }
            out << '\n';
        }
    }

    std::optional<BotPolicy> BotPolicy::load(std::istream& in, GameVariant variant)
    {
        std::string magic;
        int format = 0;
        int savedVariant = 0;
        std::size_t states = 0;
        if (!(in >> magic >> format >> savedVariant >> states) || magic != MAGIC || format != FORMAT ||
            savedVariant != static_cast<int>(variant) || states != STATES)
        {
            return std::nullopt;
        }
        BotPolicy policy;
        for (auto& row : policy.table_)
        {
            for (Cell& cell : row)
            {
                if (!(in >> cell.value >> cell.visits)) { return std::nullopt; }
            }
        }
        return policy;
    }
}
