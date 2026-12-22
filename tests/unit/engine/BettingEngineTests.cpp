#include "poker/engine/BettingEngine.hpp"

#include <gtest/gtest.h>

#include <numeric>

using namespace poker::engine;
using poker::domain::BettingStructure;
using poker::domain::ChipAmount;
using poker::domain::HandStatus;
using poker::domain::Player;
using poker::domain::PlayerId;
using poker::domain::PlayerType;

namespace
{
    ChipAmount C(std::int64_t v) { return ChipAmount(v); }

    struct Table
    {
        std::vector<Player> players;
        BettingEngine engine;
        std::int64_t initialTotal = 0;
        bool handBegun = false;

        Table(std::vector<std::int64_t> stacks, BettingStructure structure = BettingStructure::NoLimit)
            : engine(makeRules(structure), stacks.size())
        {
            std::uint32_t n = 1;
            for (const auto stack : stacks)
            {
                players.emplace_back(PlayerId(n), "P" + std::to_string(n), PlayerType::Human, C(stack));
                ++n;
                initialTotal += stack;
            }
        }

        static BettingRules makeRules(BettingStructure structure)
        {
            BettingRules rules;
            rules.structure = structure;
            rules.minimumBet = C(10);
            return rules;
        }

        /// Seat 0 is the dealer; blinds 5/10 on seats 1 and 2 (or heads-up: dealer is the small blind).
        void startPreFlop(std::int64_t fixedBet = 10, std::int64_t ante = 0)
        {
            SeatMask all(players.size(), true);
            engine.beginHand(players, all, C(ante));
            handBegun = true;
            BlindPositions positions = players.size() == 2 ? BlindPositions{0, 0, 1} : BlindPositions{0, 1, 2};
            engine.beginPreFlopRound(players, positions, C(5), C(10), C(fixedBet));
        }

        void startFlop(std::int64_t fixedBet = 10)
        {
            if (!handBegun)
            {
                engine.beginHand(players, SeatMask(players.size(), true), C(0));
                handBegun = true;
            }
            engine.beginPostFlopRound(players, 0, C(fixedBet));
        }

        std::size_t actor() const { return *engine.currentActor(); }

        poker::common::Result<ActionOutcome, ActionError> act(const ActionKind& kind)
        {
            return engine.apply(players, actor(), kind);
        }

        void must(const ActionKind& kind) { ASSERT_TRUE(act(kind)); }

        std::int64_t stack(std::size_t seat) const { return players[seat].getChipBalance().value(); }

        std::int64_t stacksPlusPot() const
        {
            std::int64_t total = engine.totalPot().value();
            for (const auto& p : players) { total += p.getChipBalance().value(); }
            return total;
        }
    };
}

// ---------------------------------------------------------------- blinds and antes

TEST(BettingBlindsTest, BlindsAreDebitedAndPreFlopActionStartsLeftOfTheBigBlind)
{
    Table t({1000, 1000, 1000, 1000});
    SeatMask all(4, true);
    t.engine.beginHand(t.players, all, C(0));
    t.engine.beginPreFlopRound(t.players, BlindPositions{0, 1, 2}, C(5), C(10), C(10));

    EXPECT_EQ(t.stack(1), 995);
    EXPECT_EQ(t.stack(2), 990);
    EXPECT_EQ(t.engine.currentBet(), C(10));
    EXPECT_EQ(t.engine.totalPot(), C(15));
    EXPECT_EQ(t.actor(), 3U);
    EXPECT_EQ(t.stacksPlusPot(), t.initialTotal);
}

TEST(BettingBlindsTest, ABlindPlayerWhoCannotCoverTheBlindPostsAllIn)
{
    Table t({1000, 3, 1000});
    t.startPreFlop();

    EXPECT_EQ(t.stack(1), 0);
    EXPECT_EQ(t.players[1].getHandStatus(), HandStatus::AllIn);
    EXPECT_EQ(t.engine.handContribution(1), C(3));
    EXPECT_EQ(t.engine.currentBet(), C(10));   // others still match the full big blind
    EXPECT_EQ(t.engine.amountToCall(0), C(10));
}

TEST(BettingBlindsTest, HeadsUpTheDealerPostsTheSmallBlindAndActsFirst)
{
    Table t({1000, 1000});
    t.startPreFlop();

    EXPECT_EQ(t.stack(0), 995);
    EXPECT_EQ(t.stack(1), 990);
    EXPECT_EQ(t.actor(), 0U);
}

TEST(BettingAnteTest, AntesGoToThePotWithoutSettingABetLevel)
{
    Table t({1000, 1000, 1000});
    t.startPreFlop(10, 2);

    EXPECT_EQ(t.engine.totalPot(), C(6 + 15));
    EXPECT_EQ(t.engine.handContribution(0), C(2));
    EXPECT_EQ(t.engine.roundContribution(0), C(0));
    EXPECT_EQ(t.engine.currentBet(), C(10));
    EXPECT_EQ(t.stacksPlusPot(), t.initialTotal);
}

TEST(BettingAnteTest, AShortStackPaysWhatItHasAndIsAllIn)
{
    Table t({1000, 1, 1000});
    SeatMask all(3, true);
    t.engine.beginHand(t.players, all, C(2));

    EXPECT_EQ(t.stack(1), 0);
    EXPECT_EQ(t.players[1].getHandStatus(), HandStatus::AllIn);
    EXPECT_EQ(t.engine.handContribution(1), C(1));
}

// ---------------------------------------------------------------- basic flow

TEST(BettingFlowTest, CallsAndABigBlindCheckCompleteTheRound)
{
    Table t({1000, 1000, 1000});
    t.startPreFlop();

    t.must(Call{});    // seat 0 (dealer)
    t.must(Call{});    // seat 1 completes the small blind
    EXPECT_FALSE(t.engine.isRoundComplete());
    EXPECT_EQ(t.actor(), 2U);   // the big blind still has the option
    t.must(Check{});

    EXPECT_TRUE(t.engine.isRoundComplete());
    EXPECT_FALSE(t.engine.currentActor().has_value());
    EXPECT_EQ(t.engine.totalPot(), C(30));
    EXPECT_EQ(t.stacksPlusPot(), t.initialTotal);
}

TEST(BettingFlowTest, TheBigBlindMayRaiseHisOption)
{
    Table t({1000, 1000, 1000});
    t.startPreFlop();
    t.must(Call{});
    t.must(Call{});

    t.must(Raise{C(30)});

    EXPECT_FALSE(t.engine.isRoundComplete());
    EXPECT_EQ(t.actor(), 0U);   // everyone must answer
}

TEST(BettingFlowTest, PostFlopRoundStartsLeftOfTheDealerAndChecksAround)
{
    Table t({1000, 1000, 1000});
    t.startFlop();

    EXPECT_EQ(t.actor(), 1U);
    t.must(Check{});
    t.must(Check{});
    EXPECT_FALSE(t.engine.isRoundComplete());
    t.must(Check{});

    EXPECT_TRUE(t.engine.isRoundComplete());
    EXPECT_EQ(t.engine.totalPot(), C(0));
}

TEST(BettingFlowTest, ABetMustBeAnsweredByEveryone)
{
    Table t({1000, 1000, 1000});
    t.startFlop();
    t.must(Bet{C(50)});   // seat 1
    t.must(Call{});       // seat 2
    EXPECT_FALSE(t.engine.isRoundComplete());
    t.must(Fold{});       // seat 0

    EXPECT_TRUE(t.engine.isRoundComplete());
    EXPECT_EQ(t.engine.totalPot(), C(100));
}

TEST(BettingFlowTest, EveryoneFoldingToOneBettorEndsTheRound)
{
    Table t({1000, 1000, 1000});
    t.startFlop();
    t.must(Bet{C(50)});
    t.must(Fold{});
    t.must(Fold{});

    EXPECT_TRUE(t.engine.isRoundComplete());
    EXPECT_EQ(t.players[0].getHandStatus(), HandStatus::Folded);
    EXPECT_EQ(t.players[2].getHandStatus(), HandStatus::Folded);
}

TEST(BettingFlowTest, FoldedPlayersAreSkippedWhenTheBettingComesBackAround)
{
    Table t({1000, 1000, 1000, 1000});
    t.startFlop();   // order: 1, 2, 3, 0
    t.must(Bet{C(20)});   // 1
    t.must(Fold{});       // 2
    t.must(Call{});       // 3
    t.must(Raise{C(60)}); // 0
    EXPECT_EQ(t.actor(), 1U);
    t.must(Call{});
    EXPECT_EQ(t.actor(), 3U);   // seat 2 is skipped
}

TEST(BettingFlowTest, RoundContributionsResetBetweenRoundsButHandContributionsDoNot)
{
    Table t({1000, 1000, 1000});
    t.startFlop();
    t.must(Bet{C(40)});
    t.must(Call{});
    t.must(Call{});
    ASSERT_TRUE(t.engine.isRoundComplete());

    t.startFlop();   // next round, same hand ledger

    EXPECT_EQ(t.engine.roundContribution(1), C(0));
    EXPECT_EQ(t.engine.currentBet(), C(0));
    EXPECT_EQ(t.engine.handContribution(1), C(40) );
}

// ---------------------------------------------------------------- rejections

TEST(BettingValidationTest, ActionsBeforeARoundStartAreRejected)
{
    Table t({1000, 1000});

    EXPECT_EQ(t.engine.apply(t.players, 0, Fold{}).error(), ActionError::NoActiveRound);
}

TEST(BettingValidationTest, OutOfTurnAndInvalidSeatsAreRejected)
{
    Table t({1000, 1000, 1000});
    t.startPreFlop();

    EXPECT_EQ(t.engine.apply(t.players, 1, Call{}).error(), ActionError::NotPlayersTurn);
    EXPECT_EQ(t.engine.apply(t.players, 9, Call{}).error(), ActionError::InvalidSeat);
}

TEST(BettingValidationTest, CheckingIsRejectedWhileAWagerIsOwed)
{
    Table t({1000, 1000, 1000});
    t.startPreFlop();

    EXPECT_EQ(t.act(Check{}).error(), ActionError::CannotCheck);
}

TEST(BettingValidationTest, CallingWithNothingOwedIsRejected)
{
    Table t({1000, 1000, 1000});
    t.startFlop();

    EXPECT_EQ(t.act(Call{}).error(), ActionError::NothingToCall);
}

TEST(BettingValidationTest, BetIsRejectedWhenAWagerExistsAndRaiseWhenNoneDoes)
{
    Table t({1000, 1000, 1000});
    t.startPreFlop();
    EXPECT_EQ(t.act(Bet{C(50)}).error(), ActionError::BetNotAllowed);

    Table u({1000, 1000, 1000});
    u.startFlop();
    EXPECT_EQ(u.act(Raise{C(50)}).error(), ActionError::NothingToRaise);
}

TEST(BettingValidationTest, ZeroAndNonIncreasingAmountsAreRejected)
{
    Table t({1000, 1000, 1000});
    t.startFlop();
    EXPECT_EQ(t.act(Bet{C(0)}).error(), ActionError::InvalidAmount);

    Table u({1000, 1000, 1000});
    u.startPreFlop();
    EXPECT_EQ(u.act(Raise{C(10)}).error(), ActionError::InvalidAmount);
    EXPECT_EQ(u.act(Raise{C(5)}).error(), ActionError::InvalidAmount);
}

TEST(BettingValidationTest, BelowMinimumBetAndRaiseAreRejected)
{
    Table t({1000, 1000, 1000});
    t.startFlop();
    EXPECT_EQ(t.act(Bet{C(9)}).error(), ActionError::BelowMinimum);

    Table u({1000, 1000, 1000});
    u.startPreFlop();
    EXPECT_EQ(u.act(Raise{C(19)}).error(), ActionError::BelowMinimum);
}

TEST(BettingValidationTest, MoreThanTheStackIsRejected)
{
    Table t({100, 1000, 1000});
    t.startFlop();
    t.must(Check{});   // seat 1
    t.must(Check{});   // seat 2
    EXPECT_EQ(t.act(Bet{C(101)}).error(), ActionError::InsufficientChips);
}

TEST(BettingValidationTest, RejectedActionsLeaveEverythingUnchanged)
{
    Table t({1000, 1000, 1000});
    t.startPreFlop();
    const auto potBefore = t.engine.totalPot();
    const auto actorBefore = t.actor();
    const auto stackBefore = t.stack(0);

    EXPECT_FALSE(t.act(Check{}));
    EXPECT_FALSE(t.act(Raise{C(15)}));
    EXPECT_FALSE(t.act(Bet{C(50)}));
    EXPECT_FALSE(t.engine.apply(t.players, 2, Fold{}));

    EXPECT_EQ(t.engine.totalPot(), potBefore);
    EXPECT_EQ(t.actor(), actorBefore);
    EXPECT_EQ(t.stack(0), stackBefore);
    EXPECT_EQ(t.players[2].getHandStatus(), HandStatus::Active);
}

TEST(BettingValidationTest, FoldedAndAllInPlayersCannotAct)
{
    Table t({1000, 1000, 1000});
    t.startFlop();
    t.must(Bet{C(1000)});   // seat 1 all-in
    EXPECT_EQ(t.engine.apply(t.players, 1, Check{}).error(), ActionError::PlayerCannotAct);
}

// ---------------------------------------------------------------- no-limit sizing

TEST(BettingNoLimitTest, MinimumRaiseIsTheLastRaiseIncrement)
{
    Table t({1000, 1000, 1000});
    t.startPreFlop();
    t.must(Raise{C(30)});   // increment 20

    const auto legal = t.engine.legalActions(t.players, t.actor());
    EXPECT_TRUE(legal.canRaise);
    EXPECT_EQ(legal.minRaiseTo, C(50));
    EXPECT_EQ(legal.maxRaiseTo, C(1000));
    EXPECT_EQ(t.act(Raise{C(49)}).error(), ActionError::BelowMinimum);
    EXPECT_TRUE(t.act(Raise{C(50)}));
}

TEST(BettingNoLimitTest, LegalActionsForTheFirstPreFlopActor)
{
    Table t({1000, 1000, 1000});
    t.startPreFlop();

    const auto legal = t.engine.legalActions(t.players, 0);

    EXPECT_TRUE(legal.canFold);
    EXPECT_FALSE(legal.canCheck);
    EXPECT_TRUE(legal.canCall);
    EXPECT_EQ(legal.callAmount, C(10));
    EXPECT_FALSE(legal.canBet);
    EXPECT_TRUE(legal.canRaise);
    EXPECT_EQ(legal.minRaiseTo, C(20));
    EXPECT_EQ(legal.maxRaiseTo, C(1000));
    EXPECT_TRUE(legal.canAllIn);
    EXPECT_EQ(legal.allInTotal, C(1000));
}

TEST(BettingNoLimitTest, LegalActionsForNonActorsAreEmpty)
{
    Table t({1000, 1000, 1000});
    t.startPreFlop();

    const auto legal = t.engine.legalActions(t.players, 1);

    EXPECT_FALSE(legal.canFold);
    EXPECT_FALSE(legal.canCall);
}

TEST(BettingNoLimitTest, ABetOnAFreshRoundHasTheBigBlindMinimum)
{
    Table t({1000, 1000, 1000});
    t.startFlop();

    const auto legal = t.engine.legalActions(t.players, 1);

    EXPECT_TRUE(legal.canCheck);
    EXPECT_TRUE(legal.canBet);
    EXPECT_EQ(legal.minBet, C(10));
    EXPECT_EQ(legal.maxBet, C(1000));
    EXPECT_FALSE(legal.canRaise);
}

TEST(BettingNoLimitTest, AllInForLessThanTheMinimumBetIsAllowed)
{
    Table t({1000, 6, 1000});
    t.startFlop();   // order 1, 2, 0

    const auto legal = t.engine.legalActions(t.players, 1);
    EXPECT_EQ(legal.minBet, C(6));
    EXPECT_EQ(legal.maxBet, C(6));
    const auto outcome = t.act(Bet{C(6)});
    ASSERT_TRUE(outcome);
    EXPECT_TRUE(outcome.value().wentAllIn);
    EXPECT_FALSE(outcome.value().fullRaise);
    EXPECT_EQ(t.players[1].getHandStatus(), HandStatus::AllIn);
}

TEST(BettingNoLimitTest, AllInActionPicksBetCallOrRaiseAsNeeded)
{
    Table t({1000, 1000, 40});
    t.startFlop();   // order 1, 2, 0
    t.must(Bet{C(100)});
    t.must(AllIn{});   // seat 2 has 40: less than a call
    EXPECT_EQ(t.stack(2), 0);
    EXPECT_EQ(t.engine.handContribution(2), C(40));
    EXPECT_EQ(t.engine.currentBet(), C(100));   // an all-in call does not move the bet
}

TEST(BettingNoLimitTest, ACallForMoreThanTheStackCommitsOnlyTheRemainingChips)
{
    Table t({1000, 1000, 40});
    t.startPreFlop();   // seat 0 acts first; seat 2 is the big blind with 30 left
    t.must(Raise{C(100)});
    t.must(Call{});

    const auto outcome = t.act(Call{});   // seat 2 owes 90 but holds 30

    ASSERT_TRUE(outcome);
    EXPECT_EQ(outcome.value().committed, C(30));
    EXPECT_TRUE(outcome.value().wentAllIn);
    EXPECT_FALSE(outcome.value().raisedBet);
    EXPECT_EQ(t.stack(2), 0);
    EXPECT_EQ(t.engine.handContribution(2), C(40));
    EXPECT_EQ(t.engine.currentBet(), C(100));
    EXPECT_TRUE(t.engine.isRoundComplete());
    EXPECT_EQ(t.stacksPlusPot(), t.initialTotal);
}

// ---------------------------------------------------------------- short all-ins (D-04)

TEST(BettingReopenTest, ShortAllInDoesNotReopenBettingForPlayersWhoAlreadyActed)
{
    Table t({150, 1000, 1000});
    t.startFlop();   // order 1, 2, 0
    t.must(Bet{C(100)});   // seat 1
    t.must(Call{});        // seat 2
    t.must(AllIn{});       // seat 0: 150 total, a short raise of 50 (< 100)

    const auto legal = t.engine.legalActions(t.players, 1);
    EXPECT_TRUE(legal.canCall);
    EXPECT_EQ(legal.callAmount, C(50));
    EXPECT_FALSE(legal.canRaise);
    EXPECT_EQ(t.act(Raise{C(300)}).error(), ActionError::BettingNotReopened);
    EXPECT_EQ(t.act(AllIn{}).error(), ActionError::BettingNotReopened);
    EXPECT_TRUE(t.act(Call{}));
}

TEST(BettingReopenTest, ThePlayerWhoHasNotActedYetMayStillRaiseAShortAllIn)
{
    Table t({1000, 1000, 150});
    t.startFlop();   // order 1, 2, 0
    t.must(Bet{C(100)});   // seat 1
    t.must(AllIn{});       // seat 2: 150, a short raise of 50

    const auto legal = t.engine.legalActions(t.players, 0);   // seat 0 has not acted yet
    EXPECT_TRUE(legal.canRaise);
    EXPECT_EQ(legal.minRaiseTo, C(250));   // the minimum increment is still 100
}

TEST(BettingReopenTest, AShortAllInDoesNotChangeTheMinimumRaise)
{
    Table t({1000, 1000, 1000, 130});
    t.startFlop();   // order 1, 2, 3, 0
    t.must(Bet{C(100)});   // seat 1, increment 100
    t.must(Call{});        // seat 2
    const auto outcome = t.act(AllIn{});   // seat 3: 130, a short raise of 30

    ASSERT_TRUE(outcome);
    EXPECT_TRUE(outcome.value().raisedBet);
    EXPECT_FALSE(outcome.value().fullRaise);
    EXPECT_EQ(t.engine.currentBet(), C(130));
    EXPECT_EQ(t.engine.minimumRaiseIncrement(), C(100));
    EXPECT_EQ(t.engine.legalActions(t.players, 0).minRaiseTo, C(230));
}

TEST(BettingReopenTest, SeveralShortRaisesThatAddUpToAFullRaiseReopenBetting)
{
    // Seat 1 bets 100 and seat 2 calls. Seats 3 and 0 raise all-in by 60 each
    // (to 160, then 220). Together they raised 120 >= 100, so seat 1 may re-raise.
    Table t({220, 1000, 1000, 160});
    t.startFlop();   // order 1, 2, 3, 0
    t.must(Bet{C(100)});   // seat 1
    t.must(Call{});        // seat 2
    t.must(AllIn{});       // seat 3: 160 total (short raise of 60)
    {
        const auto legal = t.engine.legalActions(t.players, 0);
        EXPECT_TRUE(legal.canRaise);   // seat 0 has not acted yet
    }
    t.must(AllIn{});       // seat 0: 220 total (short raise of 60 more)

    const auto legal = t.engine.legalActions(t.players, 1);
    EXPECT_EQ(t.engine.currentBet(), C(220));
    EXPECT_TRUE(legal.canRaise);
    EXPECT_EQ(legal.minRaiseTo, C(320));   // minimum raise is still one full increment (100)
}

TEST(BettingReopenTest, OneShortRaiseAloneDoesNotReopen)
{
    Table t({160, 1000, 1000, 1000});
    t.startFlop();   // order 1, 2, 3, 0
    t.must(Bet{C(100)});
    t.must(Call{});
    t.must(Call{});
    t.must(AllIn{});   // seat 0: 160, short by 40

    EXPECT_FALSE(t.engine.legalActions(t.players, 1).canRaise);
}

TEST(BettingReopenTest, AFullRaiseReopensBettingForEveryone)
{
    Table t({1000, 1000, 1000});
    t.startFlop();
    t.must(Bet{C(100)});    // 1
    t.must(Call{});         // 2
    t.must(Raise{C(200)});  // 0: full raise

    EXPECT_TRUE(t.engine.legalActions(t.players, 1).canRaise);
    t.must(Call{});
    EXPECT_TRUE(t.engine.legalActions(t.players, 2).canRaise);
}

TEST(BettingReopenTest, AnAllInRaiseOfAtLeastAFullIncrementCountsAsAFullRaise)
{
    Table t({250, 1000, 1000});
    t.startFlop();   // order 1, 2, 0
    t.must(Bet{C(100)});
    t.must(Call{});
    const auto outcome = t.act(AllIn{});   // seat 0 to 250: increment 150

    ASSERT_TRUE(outcome);
    EXPECT_TRUE(outcome.value().fullRaise);
    EXPECT_EQ(t.engine.minimumRaiseIncrement(), C(150));
    EXPECT_TRUE(t.engine.legalActions(t.players, 1).canRaise);
}

// ---------------------------------------------------------------- all-in and completion

TEST(BettingAllInTest, AllInPlayersDoNotOweFurtherActionAndTheRoundCompletes)
{
    Table t({1000, 1000, 1000});
    t.startFlop();   // order 1, 2, 0
    t.must(AllIn{});   // seat 1
    t.must(Call{});    // seat 2
    t.must(Fold{});    // seat 0

    EXPECT_TRUE(t.engine.isRoundComplete());
    EXPECT_EQ(t.players[1].getHandStatus(), HandStatus::AllIn);
    EXPECT_EQ(t.engine.totalPot(), C(2000));
    EXPECT_EQ(t.stacksPlusPot(), t.initialTotal);
}

TEST(BettingAllInTest, ALoneRemainingPlayerWithNothingToCallIsNotAskedToAct)
{
    Table t({1000, 1000});
    t.startPreFlop();   // dealer 0 is small blind
    t.must(AllIn{});    // seat 0
    t.must(Call{});     // seat 1

    EXPECT_TRUE(t.engine.isRoundComplete());
    t.startFlop();      // both all-in: no one can act
    EXPECT_TRUE(t.engine.isRoundComplete());
}

TEST(BettingAllInTest, UncalledExcessIsStillOnTheLedgerForThePotManager)
{
    Table t({1000, 100, 1000});
    t.startFlop();   // order 1, 2, 0
    t.must(AllIn{});         // seat 1: 100
    t.must(Raise{C(500)});   // seat 2
    t.must(Call{});          // seat 0

    const auto contributions = t.engine.handContributions();
    EXPECT_EQ(contributions[1], C(100));
    EXPECT_EQ(contributions[2], C(500));
    EXPECT_EQ(contributions[0], C(500));
}

// ---------------------------------------------------------------- pot limit

TEST(BettingPotLimitTest, MaximumOpeningRaiseIsThePotPlusTheCall)
{
    Table t({1000, 1000, 1000, 1000}, BettingStructure::PotLimit);
    t.startPreFlop();

    const auto legal = t.engine.legalActions(t.players, t.actor());   // seat 3
    EXPECT_EQ(legal.maxRaiseTo, C(35));   // current bet 10 + pot 15 + call 10
    EXPECT_EQ(t.act(Raise{C(36)}).error(), ActionError::AboveMaximum);
    EXPECT_TRUE(t.act(Raise{C(35)}));
}

TEST(BettingPotLimitTest, MaximumReRaiseUsesTheGrownPot)
{
    Table t({1000, 1000, 1000, 1000}, BettingStructure::PotLimit);
    t.startPreFlop();
    t.must(Raise{C(35)});   // seat 3

    const auto legal = t.engine.legalActions(t.players, t.actor());   // seat 0
    // pot 15 + 35 = 50; call 35; max = 35 + 50 + 35 = 120
    EXPECT_EQ(legal.maxRaiseTo, C(120));
    EXPECT_EQ(legal.minRaiseTo, C(60));
}

TEST(BettingPotLimitTest, MaximumBetOnALaterStreetIsThePot)
{
    Table t({1000, 1000, 1000}, BettingStructure::PotLimit);
    t.startPreFlop();
    t.must(Call{}); t.must(Call{}); t.must(Check{});   // pot 30
    t.startFlop();   // new round; the hand pot still holds 30

    const auto legal = t.engine.legalActions(t.players, t.actor());
    EXPECT_EQ(legal.maxBet, C(30));
    EXPECT_EQ(t.act(Bet{C(31)}).error(), ActionError::AboveMaximum);
    EXPECT_TRUE(t.act(Bet{C(30)}));
}

TEST(BettingPotLimitTest, AShortStackMayAlwaysGoAllInWithinTheLimit)
{
    Table t({1000, 1000, 1000, 20}, BettingStructure::PotLimit);
    t.startPreFlop();   // seat 3 has 20 and acts first
    const auto legal = t.engine.legalActions(t.players, 3);

    EXPECT_EQ(legal.maxRaiseTo, C(20));
    EXPECT_TRUE(t.act(AllIn{}));
}

// ---------------------------------------------------------------- fixed limit

TEST(BettingFixedLimitTest, BetsAndRaisesAreExactlyOneBetSize)
{
    Table t({1000, 1000, 1000}, BettingStructure::FixedLimit);
    t.startFlop(10);

    const auto legal = t.engine.legalActions(t.players, 1);
    EXPECT_EQ(legal.minBet, C(10));
    EXPECT_EQ(legal.maxBet, C(10));
    EXPECT_EQ(t.act(Bet{C(20)}).error(), ActionError::AboveMaximum);
    EXPECT_EQ(t.act(Bet{C(5)}).error(), ActionError::BelowMinimum);
    t.must(Bet{C(10)});

    const auto next = t.engine.legalActions(t.players, 2);
    EXPECT_EQ(next.minRaiseTo, C(20));
    EXPECT_EQ(next.maxRaiseTo, C(20));
    EXPECT_EQ(t.act(Raise{C(30)}).error(), ActionError::AboveMaximum);
}

TEST(BettingFixedLimitTest, FourBetsCapTheRound)
{
    Table t({1000, 1000, 1000}, BettingStructure::FixedLimit);
    t.startFlop(10);
    t.must(Bet{C(10)});     // bet 1
    t.must(Raise{C(20)});   // bet 2
    t.must(Raise{C(30)});   // bet 3
    t.must(Raise{C(40)});   // bet 4 (cap)

    const auto legal = t.engine.legalActions(t.players, t.actor());
    EXPECT_FALSE(legal.canRaise);
    EXPECT_TRUE(legal.canCall);
    EXPECT_EQ(t.act(Raise{C(50)}).error(), ActionError::RaiseCapReached);
}

TEST(BettingFixedLimitTest, PreFlopTheBigBlindCountsAsTheFirstBet)
{
    Table t({1000, 1000, 1000}, BettingStructure::FixedLimit);
    t.startPreFlop(10);
    t.must(Raise{C(20)});   // bet 2
    t.must(Raise{C(30)});   // bet 3
    t.must(Raise{C(40)});   // bet 4

    EXPECT_FALSE(t.engine.legalActions(t.players, t.actor()).canRaise);
}

TEST(BettingFixedLimitTest, TheCapDoesNotApplyHeadsUpByDefault)
{
    Table t({1000, 1000}, BettingStructure::FixedLimit);
    t.startFlop(10);   // heads-up post-flop: seat 1 first
    t.must(Bet{C(10)});
    t.must(Raise{C(20)});
    t.must(Raise{C(30)});
    t.must(Raise{C(40)});

    EXPECT_TRUE(t.engine.legalActions(t.players, t.actor()).canRaise);
    EXPECT_TRUE(t.act(Raise{C(50)}));
}

TEST(BettingFixedLimitTest, ASecondRoundUsesItsOwnBetSize)
{
    Table t({1000, 1000, 1000}, BettingStructure::FixedLimit);
    t.startFlop(20);

    EXPECT_EQ(t.engine.legalActions(t.players, 1).minBet, C(20));
}

// ---------------------------------------------------------------- conservation

TEST(BettingInvariantTest, ChipsAreConservedThroughALongSequence)
{
    Table t({500, 800, 300, 1200});
    t.startPreFlop(10, 1);
    t.must(Raise{C(40)});
    t.must(Call{});
    t.must(Fold{});
    t.must(Raise{C(120)});
    t.must(Call{});
    t.must(AllIn{});
    EXPECT_EQ(t.stacksPlusPot(), t.initialTotal);

    while (!t.engine.isRoundComplete()) { t.must(Call{}); }
    EXPECT_EQ(t.stacksPlusPot(), t.initialTotal);
    for (const auto& p : t.players) { EXPECT_GE(p.getChipBalance().value(), 0); }
}
