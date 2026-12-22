// Randomized betting rounds. Every move is drawn from legalActions(), so the engine must
// accept all of them; invariants are checked after each step. Seeds appear in failure
// messages so a failing round can be replayed (TESTING_STRATEGY.md §14).

#include "poker/common/SeededRandomProvider.hpp"
#include "poker/engine/BettingEngine.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

using namespace poker::engine;
using poker::common::SeededRandomProvider;
using poker::domain::BettingStructure;
using poker::domain::ChipAmount;
using poker::domain::HandStatus;
using poker::domain::Player;
using poker::domain::PlayerId;
using poker::domain::PlayerType;

namespace
{
    ActionKind chooseMove(const LegalActions& legal, SeededRandomProvider& random)
    {
        std::vector<ActionKind> moves;
        if (legal.canFold) { moves.push_back(Fold{}); }
        if (legal.canCheck) { moves.push_back(Check{}); moves.push_back(Check{}); }
        if (legal.canCall) { moves.push_back(Call{}); moves.push_back(Call{}); }
        if (legal.canBet)
        {
            const auto lo = legal.minBet.value(), hi = legal.maxBet.value();
            moves.push_back(Bet{ChipAmount(lo)});
            moves.push_back(Bet{ChipAmount(hi)});
            moves.push_back(Bet{ChipAmount(lo + static_cast<std::int64_t>(random.nextBelow(static_cast<std::size_t>(hi - lo + 1))))});
        }
        if (legal.canRaise)
        {
            const auto lo = legal.minRaiseTo.value(), hi = legal.maxRaiseTo.value();
            moves.push_back(Raise{ChipAmount(lo)});
            moves.push_back(Raise{ChipAmount(hi)});
            moves.push_back(Raise{ChipAmount(lo + static_cast<std::int64_t>(random.nextBelow(static_cast<std::size_t>(hi - lo + 1))))});
        }
        if (legal.canAllIn) { moves.push_back(AllIn{}); }
        return moves[random.nextBelow(moves.size())];
    }
}

TEST(BettingSimulationTest, RandomLegalPlayKeepsEveryInvariant)
{
    for (std::uint64_t seed = 1; seed <= 600; ++seed)
    {
        SeededRandomProvider random(seed * 104729);
        const std::size_t seats = 2 + random.nextBelow(8);
        const BettingStructure structure = static_cast<BettingStructure>(random.nextBelow(3));
        const std::int64_t ante = random.nextBelow(3) == 0 ? 2 : 0;
        const std::string context = "seed=" + std::to_string(seed) + " seats=" + std::to_string(seats) +
                                    " structure=" + std::to_string(static_cast<int>(structure));

        std::vector<Player> players;
        std::int64_t total = 0;
        for (std::size_t i = 0; i < seats; ++i)
        {
            const std::int64_t stack = 1 + static_cast<std::int64_t>(random.nextBelow(400));
            players.emplace_back(PlayerId(static_cast<std::uint32_t>(i + 1)), "P", PlayerType::Human, ChipAmount(stack));
            total += stack;
        }

        BettingRules rules;
        rules.structure = structure;
        rules.minimumBet = ChipAmount(10);
        BettingEngine engine(rules, seats);
        engine.beginHand(players, SeatMask(seats, true), ChipAmount(ante));
        const BlindPositions positions = seats == 2 ? BlindPositions{0, 0, 1} : BlindPositions{0, 1, 2};
        engine.beginPreFlopRound(players, positions, ChipAmount(5), ChipAmount(10), ChipAmount(10));

        for (int round = 0; round < 4; ++round)
        {
            if (round > 0) { engine.beginPostFlopRound(players, 0, ChipAmount(round >= 2 ? 20 : 10)); }
            int steps = 0;
            while (engine.currentActor())
            {
                ASSERT_LT(++steps, 400) << context << ": round does not terminate";
                const std::size_t seat = *engine.currentActor();
                const LegalActions legal = engine.legalActions(players, seat);
                ASSERT_TRUE(legal.canFold) << context << ": the actor must always be able to fold";
                const ActionKind move = chooseMove(legal, random);

                const auto result = engine.apply(players, seat, move);
                ASSERT_TRUE(result) << context << ": a legal move was rejected, error "
                                    << static_cast<int>(result.error());

                std::int64_t stacks = 0, contributed = 0;
                for (std::size_t s = 0; s < seats; ++s)
                {
                    const auto stack = players[s].getChipBalance().value();
                    ASSERT_GE(stack, 0) << context;
                    stacks += stack;
                    contributed += engine.handContribution(s).value();
                    ASSERT_LE(engine.roundContribution(s).value(), engine.handContribution(s).value()) << context;
                    ASSERT_LE(engine.roundContribution(s).value(), engine.currentBet().value()) << context;
                    if (stack == 0 && players[s].getHandStatus() == HandStatus::Active)
                    {
                        FAIL() << context << ": a player with no chips must be marked all-in";
                    }
                }
                ASSERT_EQ(stacks + engine.totalPot().value(), total) << context << ": chip conservation";
                ASSERT_EQ(contributed, engine.totalPot().value()) << context;
            }
            ASSERT_TRUE(engine.isRoundComplete()) << context;
        }
    }
}

TEST(BettingSimulationTest, IllegalMovesAreRejectedWithoutChangingState)
{
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        SeededRandomProvider random(seed);
        std::vector<Player> players;
        for (std::uint32_t i = 1; i <= 4; ++i)
        {
            players.emplace_back(PlayerId(i), "P", PlayerType::Human, ChipAmount(1000));
        }
        BettingRules rules;
        BettingEngine engine(rules, 4);
        engine.beginHand(players, SeatMask(4, true), ChipAmount(0));
        engine.beginPreFlopRound(players, BlindPositions{0, 1, 2}, ChipAmount(5), ChipAmount(10), ChipAmount(10));

        const auto potBefore = engine.totalPot();
        const auto actorBefore = engine.currentActor();
        const std::size_t seat = *actorBefore;
        const std::int64_t tooMuch = 1001 + static_cast<std::int64_t>(random.nextBelow(5000));

        EXPECT_FALSE(engine.apply(players, seat, Raise{ChipAmount(tooMuch)})) << "seed=" << seed;
        EXPECT_FALSE(engine.apply(players, seat, Raise{ChipAmount(11 + static_cast<std::int64_t>(random.nextBelow(8)))})) << "seed=" << seed;
        EXPECT_FALSE(engine.apply(players, (seat + 1) % 4, Call{})) << "seed=" << seed;

        EXPECT_EQ(engine.totalPot(), potBefore);
        EXPECT_EQ(engine.currentActor(), actorBefore);
        EXPECT_EQ(players[seat].getChipBalance(), ChipAmount(1000));
    }
}
