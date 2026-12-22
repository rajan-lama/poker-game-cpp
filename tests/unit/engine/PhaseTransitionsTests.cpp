#include "poker/engine/PhaseTransitions.hpp"

#include <gtest/gtest.h>

#include <vector>

using namespace poker::engine;
using poker::domain::GameVariant;

namespace
{
    std::vector<GamePhase> walk(GameVariant variant)
    {
        std::vector<GamePhase> phases{GamePhase::Waiting};
        while (phases.back() != GamePhase::Completed)
        {
            phases.push_back(*PhaseTransitions::nextPhase(variant, phases.back()));
        }
        return phases;
    }
}

TEST(PhaseTransitionsTest, HoldemFollowsTheDocumentedOrder)
{
    const std::vector<GamePhase> expected{GamePhase::Waiting,  GamePhase::Starting, GamePhase::Dealing,
                                          GamePhase::PreFlop,  GamePhase::Flop,     GamePhase::Turn,
                                          GamePhase::River,    GamePhase::Showdown, GamePhase::Settlement,
                                          GamePhase::Completed};

    EXPECT_EQ(walk(GameVariant::TexasHoldem), expected);
}

TEST(PhaseTransitionsTest, OmahaFollowsTheSameOrderAsHoldem)
{
    EXPECT_EQ(walk(GameVariant::Omaha), walk(GameVariant::TexasHoldem));
}

TEST(PhaseTransitionsTest, FiveCardDrawHasADrawBetweenTwoBettingRounds)
{
    const std::vector<GamePhase> expected{GamePhase::Waiting,           GamePhase::Starting,
                                          GamePhase::Dealing,           GamePhase::FirstBettingRound,
                                          GamePhase::Draw,              GamePhase::SecondBettingRound,
                                          GamePhase::Showdown,          GamePhase::Settlement,
                                          GamePhase::Completed};

    EXPECT_EQ(walk(GameVariant::FiveCardDraw), expected);
}

TEST(PhaseTransitionsTest, CompletedLeadsToTheNextHand)
{
    EXPECT_EQ(PhaseTransitions::nextPhase(GameVariant::TexasHoldem, GamePhase::Completed), GamePhase::Starting);
    EXPECT_TRUE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::Completed, GamePhase::Starting));
}

TEST(PhaseTransitionsTest, PhasesOfAnotherVariantHaveNoSuccessor)
{
    EXPECT_FALSE(PhaseTransitions::nextPhase(GameVariant::TexasHoldem, GamePhase::Draw).has_value());
    EXPECT_FALSE(PhaseTransitions::nextPhase(GameVariant::FiveCardDraw, GamePhase::Flop).has_value());
}

TEST(PhaseTransitionsTest, IdentifiesBettingPhases)
{
    for (const GamePhase phase : {GamePhase::PreFlop, GamePhase::Flop, GamePhase::Turn, GamePhase::River,
                                  GamePhase::FirstBettingRound, GamePhase::SecondBettingRound})
    {
        EXPECT_TRUE(PhaseTransitions::isBettingPhase(phase)) << phaseName(phase);
    }
    for (const GamePhase phase : {GamePhase::Waiting, GamePhase::Starting, GamePhase::Dealing, GamePhase::Draw,
                                  GamePhase::Showdown, GamePhase::Settlement, GamePhase::Completed})
    {
        EXPECT_FALSE(PhaseTransitions::isBettingPhase(phase)) << phaseName(phase);
    }
}

TEST(PhaseTransitionsTest, NormalTransitionsAreValid)
{
    EXPECT_TRUE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::PreFlop, GamePhase::Flop));
    EXPECT_TRUE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::River, GamePhase::Showdown));
    EXPECT_TRUE(PhaseTransitions::isValidTransition(GameVariant::FiveCardDraw, GamePhase::Draw, GamePhase::SecondBettingRound));
}

TEST(PhaseTransitionsTest, SkippingAndReversingPhasesIsInvalid)
{
    EXPECT_FALSE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::PreFlop, GamePhase::Turn));
    EXPECT_FALSE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::Flop, GamePhase::PreFlop));
    EXPECT_FALSE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::Turn, GamePhase::Showdown));
    EXPECT_FALSE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::Showdown, GamePhase::Flop));
    EXPECT_FALSE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::Completed, GamePhase::Flop));
}

TEST(PhaseTransitionsTest, RiverCannotPrecedeFlop)
{
    EXPECT_FALSE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::PreFlop, GamePhase::River));
}

TEST(PhaseTransitionsTest, EveryBettingPhaseMayEndEarlyAtSettlement)
{
    for (const GamePhase phase : {GamePhase::PreFlop, GamePhase::Flop, GamePhase::Turn, GamePhase::River})
    {
        EXPECT_TRUE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, phase, GamePhase::Settlement));
    }
    EXPECT_TRUE(PhaseTransitions::isValidTransition(GameVariant::FiveCardDraw, GamePhase::FirstBettingRound, GamePhase::Settlement));
}

TEST(PhaseTransitionsTest, NonBettingPhasesCannotJumpToSettlement)
{
    EXPECT_FALSE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::Dealing, GamePhase::Settlement));
    EXPECT_FALSE(PhaseTransitions::isValidTransition(GameVariant::TexasHoldem, GamePhase::Showdown, GamePhase::Completed));
}

TEST(PhaseTransitionsTest, SequencesStartAtStartingAndEndAtCompleted)
{
    for (const GameVariant variant : {GameVariant::TexasHoldem, GameVariant::Omaha, GameVariant::FiveCardDraw})
    {
        const auto sequence = PhaseTransitions::sequence(variant);
        EXPECT_EQ(sequence.front(), GamePhase::Starting);
        EXPECT_EQ(sequence.back(), GamePhase::Completed);
    }
}

TEST(PhaseNameTest, NamesArePrintable)
{
    EXPECT_EQ(phaseName(GamePhase::PreFlop), "Pre-Flop");
    EXPECT_EQ(phaseName(GamePhase::Showdown), "Showdown");
}
