#include "poker/application/BotTrainer.hpp"

#include "poker/application/BotPlayer.hpp"
#include "poker/common/SeededRandomProvider.hpp"
#include "poker/engine/GameEngine.hpp"

#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace poker::application
{
    using namespace poker::engine;
    using common::SeededRandomProvider;
    using domain::GameVariant;
    using Choice = BotPolicy::Choice;

    namespace
    {
        constexpr std::size_t HANDS_PER_TABLE = 10;

        struct Decision
        {
            std::size_t player;   ///< Index in seat order.
            std::size_t state;
            Choice choice;
            std::int64_t stack;   ///< Chips behind when deciding: what folding here would keep.
        };

        GameEngine makeTable(GameVariant variant, std::size_t players, SeededRandomProvider& random)
        {
            auto config = domain::GameConfig::defaultsFor(variant);
            config.dealerStartingSeat = random.nextBelow(players);
            std::vector<PlayerRegistration> seats;
            for (std::size_t i = 1; i <= players; ++i)
            {
                seats.push_back({domain::PlayerId(static_cast<std::uint32_t>(i)), "P" + std::to_string(i)});
            }
            const auto seed = static_cast<std::uint64_t>(random.nextBelow(1U << 30U));
            return GameEngine::create(config, seats, std::make_unique<SeededRandomProvider>(seed)).value();
        }

        std::size_t seatOf(domain::PlayerId id) { return static_cast<std::size_t>(id.value()) - 1; }

        void apply(GameEngine& engine, domain::PlayerId actor, const BotMove& move)
        {
            const bool accepted = std::holds_alternative<BotDraw>(move)
                                      ? static_cast<bool>(engine.processDraw(actor, std::get<BotDraw>(move).discards))
                                      : static_cast<bool>(engine.processAction({actor, std::get<ActionKind>(move)}));
            if (!accepted) { throw std::logic_error("a computer player chose an illegal move"); }
        }

        /// Exploring choice for a learner: mostly the best known, sometimes any legal one.
        std::pair<Choice, ActionKind> explore(const BotPolicy& policy, const PlayerGameView& view, std::size_t state,
                                              double epsilon, SeededRandomProvider& random)
        {
            std::vector<std::pair<Choice, ActionKind>> legal;
            for (std::size_t i = 0; i < BotPolicy::CHOICES; ++i)
            {
                const auto choice = static_cast<Choice>(i);
                if (auto action = BotPolicy::actionFor(choice, view)) { legal.emplace_back(choice, *action); }
            }
            if (static_cast<double>(random.nextBelow(1000)) < epsilon * 1000.0) { return legal[random.nextBelow(legal.size())]; }
            std::size_t best = 0;
            for (std::size_t i = 0; i < legal.size(); ++i)
            {
                // Anything not yet tried often enough goes first.
                if (policy.visits(state, legal[i].first) < BotPolicy::MIN_VISITS) { return legal[i]; }
                if (policy.value(state, legal[i].first) > policy.value(state, legal[best].first)) { best = i; }
            }
            return legal[best];
        }
    }

    BotPolicy trainPolicy(GameVariant variant, std::size_t hands, std::uint64_t seed)
    {
        BotPolicy policy;
        SeededRandomProvider random(seed);
        std::size_t played = 0;
        while (played < hands)
        {
            const std::size_t players = 2 + random.nextBelow(5);
            auto engine = makeTable(variant, players, random);
            // Some seats learn and the rest follow the rules, so the policy meets both kinds of opponent.
            std::vector<bool> learns(players);
            for (std::size_t i = 0; i < players; ++i) { learns[i] = i == 0 || random.nextBelow(2) == 0; }

            for (std::size_t hand = 0; hand < HANDS_PER_TABLE && played < hands && !engine.isSessionOver(); ++hand, ++played)
            {
                const double progress = static_cast<double>(played) / static_cast<double>(hands);
                const double epsilon = 0.3 - 0.25 * progress;
                std::vector<Decision> decisions;
                if (!engine.startHand()) { break; }
                while (engine.phase() != GamePhase::Completed)
                {
                    const auto actor = engine.currentPlayer().value();
                    const auto view = engine.playerView(actor).value();
                    if (!learns[seatOf(actor)] || !view.legalActions)
                    {
                        apply(engine, actor, chooseBotMove(view, variant));
                        continue;
                    }
                    const std::size_t state = BotPolicy::stateOf(view, variant);
                    const auto [choice, action] = explore(policy, view, state, epsilon, random);
                    decisions.push_back({seatOf(actor), state, choice, view.publicView.players[seatOf(actor)].chips.value()});
                    apply(engine, actor, action);
                }
                // Monte Carlo update: what each decision went on to win or lose from that point.
                const auto after = engine.publicView();
                const auto unit = static_cast<double>(engine.config().bigBlind.value());
                for (const Decision& d : decisions)
                {
                    policy.learn(d.state, d.choice, static_cast<double>(after.players[d.player].chips.value() - d.stack) / unit);
                }
            }
        }
        return policy;
    }

    Evaluation evaluatePolicy(const BotPolicy& policy, GameVariant variant, std::size_t hands, std::uint64_t seed)
    {
        SeededRandomProvider random(seed);
        Evaluation result;
        double sum = 0.0;
        double squares = 0.0;
        while (result.hands < hands)
        {
            const std::size_t players = 2 + random.nextBelow(5);
            auto engine = makeTable(variant, players, random);
            const std::size_t learned = random.nextBelow(players);
            for (std::size_t hand = 0; hand < HANDS_PER_TABLE && result.hands < hands && !engine.isSessionOver(); ++hand)
            {
                const auto before = engine.publicView().players[learned];
                if (before.seatStatus == domain::SeatStatus::Eliminated || !engine.startHand()) { break; }
                while (engine.phase() != GamePhase::Completed)
                {
                    const auto actor = engine.currentPlayer().value();
                    const BotPolicy* mine = seatOf(actor) == learned ? &policy : nullptr;
                    apply(engine, actor, chooseBotMove(engine.playerView(actor).value(), variant, mine));
                }
                const auto won = static_cast<double>(engine.publicView().players[learned].chips.value() - before.chips.value()) /
                                 static_cast<double>(engine.config().bigBlind.value());
                sum += won;
                squares += won * won;
                ++result.hands;
            }
        }
        if (result.hands > 1)
        {
            const auto n = static_cast<double>(result.hands);
            const double mean = sum / n;
            const double variance = (squares - n * mean * mean) / (n - 1.0);
            result.bigBlindsPer100 = mean * 100.0;
            result.margin = 1.96 * std::sqrt(variance / n) * 100.0;
        }
        return result;
    }
}
