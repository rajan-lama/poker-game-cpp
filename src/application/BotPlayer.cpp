#include "poker/application/BotPlayer.hpp"

#include "poker/evaluation/ShowdownEvaluator.hpp"

#include <algorithm>
#include <array>

namespace poker::application
{
    using namespace poker::engine;
    using domain::Card;
    using domain::GameVariant;
    using domain::Rank;
    using evaluation::HandCategory;

    namespace
    {
        enum class Strength { Weak, Medium, Strong };

        std::array<int, 15> rankCounts(const std::vector<Card>& cards)
        {
            std::array<int, 15> counts{};
            for (const Card& card : cards) { ++counts[static_cast<std::size_t>(card.getRank())]; }
            return counts;
        }

        /// Before the board: pairs and big cards among the player's own cards.
        Strength startingStrength(const std::vector<Card>& cards)
        {
            const auto counts = rankCounts(cards);
            int bestPair = 0;
            int kings = 0;
            int tens = 0;
            for (const Card& card : cards)
            {
                const int rank = static_cast<int>(card.getRank());
                if (counts[static_cast<std::size_t>(rank)] >= 2) { bestPair = std::max(bestPair, rank); }
                if (card.getRank() >= Rank::King) { ++kings; }
                if (card.getRank() >= Rank::Ten) { ++tens; }
            }
            if (bestPair >= static_cast<int>(Rank::Ten) || kings >= 2) { return Strength::Strong; }
            if (bestPair > 0 || tens >= 2 || counts[static_cast<std::size_t>(Rank::Ace)] > 0) { return Strength::Medium; }
            return Strength::Weak;
        }

        Strength madeStrength(const PlayerGameView& view, GameVariant variant)
        {
            const evaluation::ExactHoleCards exact =
                variant == GameVariant::Omaha ? evaluation::ExactHoleCards{2} : std::nullopt;
            const auto best = evaluation::ShowdownEvaluator::evaluate(view.holeCards, view.publicView.communityCards, exact);
            if (!best) { return Strength::Weak; }
            const HandCategory category = best.value().getCategory();
            if (category >= HandCategory::TwoPair) { return Strength::Strong; }
            if (category == HandCategory::OnePair) { return Strength::Medium; }
            const bool aceHighDraw = variant == GameVariant::FiveCardDraw &&
                                     best.value().getComparisonRanks().front() == Rank::Ace;
            return aceHighDraw ? Strength::Medium : Strength::Weak;
        }

        ActionKind bettingMove(const PlayerGameView& view, const LegalActions& legal, Strength strength)
        {
            std::int64_t ownRoundBet = 0;
            for (const auto& player : view.publicView.players)
            {
                if (player.id == view.viewer) { ownRoundBet = player.roundBet.value(); }
            }
            const std::int64_t pot = view.publicView.pot.value();
            const std::int64_t price = legal.callAmount.value();

            if (strength == Strength::Strong)
            {
                if (legal.canBet) { return Bet{legal.minBet}; }
                // At most one raise per round: once it has chips in the round it only calls.
                if (legal.canRaise && ownRoundBet == 0) { return Raise{legal.minRaiseTo}; }
            }
            if (legal.canCheck) { return Check{}; }
            if (legal.canCall)
            {
                const bool worthIt = strength == Strength::Strong ||
                                     (strength == Strength::Medium ? price * 2 <= pot : price * 4 <= pot);
                if (worthIt) { return Call{}; }
            }
            return Fold{};
        }

        /// Keeps made hands and groups; otherwise keeps the two highest cards. Never exceeds the limit.
        BotDraw drawMove(const PlayerGameView& view, std::size_t maxDiscards)
        {
            const auto best = evaluation::ShowdownEvaluator::evaluate(view.holeCards, {}, std::nullopt);
            if (best && best.value().getCategory() >= HandCategory::Straight) { return {}; }

            const auto counts = rankCounts(view.holeCards);
            std::vector<Card> singles;
            for (const Card& card : view.holeCards)
            {
                if (counts[static_cast<std::size_t>(card.getRank())] == 1) { singles.push_back(card); }
            }
            std::sort(singles.begin(), singles.end(), [](const Card& a, const Card& b) { return a.getRank() < b.getRank(); });
            const std::size_t keep = singles.size() == view.holeCards.size() ? 2 : 0;
            const std::size_t unwanted = singles.size() > keep ? singles.size() - keep : 0;
            singles.erase(singles.begin() + static_cast<std::ptrdiff_t>(std::min(unwanted, maxDiscards)), singles.end());
            return BotDraw{singles};
        }
    }

    BotMove chooseBotMove(const PlayerGameView& view, GameVariant variant, const BotPolicy* policy)
    {
        if (view.maxDiscards) { return drawMove(view, *view.maxDiscards); }
        if (!view.legalActions) { return ActionKind{Fold{}}; }   // not its turn: the engine will refuse
        if (policy != nullptr)
        {
            if (const auto learned = policy->bestAction(view, variant)) { return *learned; }
        }
        const bool beforeBoard = variant != GameVariant::FiveCardDraw && view.publicView.communityCards.empty();
        const Strength strength = beforeBoard ? startingStrength(view.holeCards) : madeStrength(view, variant);
        return bettingMove(view, *view.legalActions, strength);
    }
}
