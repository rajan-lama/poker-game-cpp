# TESTING_STRATEGY.md

# Modular Poker Game Engine – C++

**Document Version:** 1.0  
**Status:** Initial Testing Specification  
**Architecture Reference:** ARCHITECTURE.md  
**Rules Reference:** GAME_RULES.md  
**Class Reference:** CLASS_DESIGN.md  
**Testing Framework:** GoogleTest  
**Build System:** CMake  
**Implementation Status:** Not started

---

# 1. Introduction

## 1.1 Purpose

This document defines the testing strategy for the modular poker game engine.

The objective is to ensure that every component behaves correctly, poker rules are implemented accurately, and the complete application maintains consistent game state.

Testing must cover:

- Individual domain components.
- Poker hand evaluation.
- Variant-specific rules.
- Betting operations.
- Pot calculations.
- Game lifecycle.
- Player interactions.
- CLI and GUI integration.
- Automated game simulations.

## 1.2 Testing Objectives

1. Verify individual class responsibilities.
2. Validate poker hand rankings.
3. Validate betting rules.
4. Prevent invalid card distribution.
5. Guarantee chip accounting integrity.
6. Detect invalid game-state transitions.
7. Verify all supported poker variants.
8. Test multiplayer scenarios.
9. Detect regressions when adding features.
10. Validate future GUI and network integration.

## 1.3 Testing Philosophy

The project should follow these principles:

- Test behavior rather than implementation details.
- Test components independently.
- Use deterministic test data.
- Cover normal and exceptional conditions.
- Automate repetitive tests.
- Test edge cases explicitly.
- Maintain regression tests.
- Avoid dependence on real-time user interaction.
- Verify business invariants throughout the game lifecycle.

---

# 2. Testing Levels

The project will use five primary testing levels.

| Level                  | Purpose                                            |
| ---------------------- | -------------------------------------------------- |
| Unit Testing           | Test individual classes and methods                |
| Integration Testing    | Test interactions between components               |
| System Testing         | Test complete poker games                          |
| Randomized Invariant Testing | Verify general invariants across many seeded random inputs |
| Simulation Testing     | Run automated games and detect unexpected behavior |

All levels should be automated wherever practical.

---

# 3. Testing Environment

## 3.1 Development Environment

Recommended tools:

| Tool                       | Purpose                       |
| -------------------------- | ----------------------------- |
| GoogleTest                 | Unit and integration testing  |
| CMake                      | Build and test configuration  |
| CTest                      | Test execution                |
| GCC / Clang / MSVC         | Compiler validation           |
| AddressSanitizer           | Detect memory errors          |
| UndefinedBehaviorSanitizer | Detect undefined behavior     |
| clang-tidy                 | Static analysis               |
| Code coverage tooling      | Measure test coverage         |

## 3.2 Supported Platforms

Tests should be executed on:

- Linux.
- Windows.
- macOS.

At minimum, the initial CI pipeline validates Linux and macOS builds. Windows (MSVC) is added later.

## 3.3 Test Configuration

The testing environment must support:

- Fixed random seeds.
- Deterministic card sequences.
- Controlled player configurations.
- Configurable chip balances.
- Predefined betting actions.
- Repeatable game scenarios.

Tests must not depend on uncontrolled random outcomes.

---

# 4. Unit Testing Strategy

Unit tests must validate each major class independently.

## 4.1 Card Tests

**Component:** Card

### Positive Tests

- Create a valid card.
- Retrieve its suit.
- Retrieve its rank.
- Compare two identical cards.
- Compare two cards with different suits.
- Compare two cards with different ranks.

### Negative Tests

- Reject invalid suit values.
- Reject invalid rank values.
- Reject invalid card construction.

### Acceptance Criteria

- Every valid card represents one valid suit and rank.
- Equal cards must compare equal.
- Different cards must compare unequal.

## 4.2 Deck Tests

**Component:** Deck

### Positive Tests

- Initialize a standard deck.
- Verify 52 cards exist.
- Shuffle the deck.
- Draw a card.
- Draw multiple cards.
- Reset the deck.

### Negative Tests

- Draw from an empty deck.
- Attempt to initialize an invalid deck.
- Attempt to draw more than 52 cards without resetting.

### Integrity Tests

- Every suit has exactly 13 cards.
- Every rank appears exactly four times.
- No duplicate cards exist.
- Every card belongs to the standard deck.

### Acceptance Criteria

A fully initialized deck must contain exactly 52 unique cards.

## 4.3 Hand Tests

**Component:** Hand

### Positive Tests

- Create an empty hand.
- Add cards.
- Retrieve cards.
- Remove a card when allowed.
- Clear the hand.
- Check the card count.

### Negative Tests

- Add duplicate cards to the same valid game context.
- Remove a card that does not exist.
- Perform invalid card replacement.
- Exceed configured card limits.

### Acceptance Criteria

Hand operations must preserve the configured card constraints.

## 4.4 Player Tests

**Component:** Player

### Positive Tests

- Create a player.
- Assign an identifier.
- Assign a name.
- Set initial chips.
- Deduct chips.
- Add chips.
- Change player status.
- Reset player for a new hand.

### Negative Tests

- Deduct more chips than available.
- Apply an invalid chip amount.
- Perform invalid status transitions.
- Use duplicate player identifiers in a game.

### Acceptance Criteria

A player's chip balance must never become negative.

## 4.5 Pot Tests

**Component:** Pot

### Positive Tests

- Initialize an empty pot.
- Add contributions.
- Retrieve pot amount.
- Add eligible players.
- Check player eligibility.

### Negative Tests

- Add invalid contributions.
- Add duplicate or invalid eligibility entries.
- Distribute to an ineligible player.

### Acceptance Criteria

Pot amounts and eligibility information must remain consistent.

---

# 5. Hand Evaluation Testing

This is one of the highest-priority testing areas.

The evaluator must be tested against predefined card combinations with known results.

## 5.1 Hand Ranking Tests

| Test ID | Hand                        | Expected Result |
| ------- | --------------------------- | --------------- |
| HE-001  | A, K, Q, J, 10 same suit    | Straight Flush (Ace-high, displayed as Royal Flush) |
| HE-002  | 9, 8, 7, 6, 5 same suit     | Straight Flush  |
| HE-003  | Four Kings                  | Four of a Kind  |
| HE-004  | Three Queens and two Tens   | Full House      |
| HE-005  | Five cards same suit        | Flush           |
| HE-006  | 9, 8, 7, 6, 5 mixed suits   | Straight        |
| HE-007  | Three Jacks                 | Three of a Kind |
| HE-008  | Two pairs of Kings and Tens | Two Pair        |
| HE-009  | Two Aces                    | One Pair        |
| HE-010  | No qualifying combination   | High Card       |

## 5.2 Tie-Breaker Tests

### Straight Flush

- Higher straight beats lower straight.
- Equal straight-high values produce a tie.

### Four of a Kind

- Higher four-card combination wins.
- Equal four-card combinations compare kickers.

### Full House

- Higher three-of-a-kind component wins.
- Equal three-of-a-kind components compare pairs.

### Flush

- Compare highest card.
- If equal, compare subsequent cards.
- Identical rank sequences produce a tie.

### Straight

- Higher straight wins.
- Ace-low straight is lower than a Six-high straight.

### Three of a Kind

- Compare the triplet.
- Compare first kicker.
- Compare second kicker.

### Two Pair

- Compare highest pair.
- Compare lower pair.
- Compare kicker.

### One Pair

- Compare the pair.
- Compare all remaining kickers in order.

### High Card

- Compare all five ranks in descending order.

## 5.3 Ace Tests

Required cases:

| Scenario   | Expected Result    |
| ---------- | ------------------ |
| A-2-3-4-5  | Valid straight     |
| 10-J-Q-K-A | Valid straight     |
| Q-K-A-2-3  | Invalid straight   |
| A-K-Q-J-10 | Highest straight   |
| 5-4-3-2-A  | Five-high straight |

## 5.4 Suit Tests

- Different suits must not break a tie.
- A flush must require five cards of the same suit.
- Identical rank sequences in different suits must compare equally when their hand categories and values match.

## 5.5 Combination Selection Tests

When more than five cards are available:

- The strongest valid five-card combination must be selected.
- Weaker combinations must not override stronger combinations.
- The returned five cards must belong to the available cards.
- Duplicate card usage must be impossible.

## 5.5a Engine Lifecycle Simulation

`tests/simulation/EngineSimulationTests.cpp` plays 300 seeded sessions (2–9 players, Hold'em and Omaha, all three betting structures, random stacks and antes, up to 40 hands each) with moves drawn at random from each player's legal actions. After every step it checks: chip conservation (stacks plus pot), pot equals contributions, no duplicate card, board size for the phase, only an active player is asked to act and always has legal actions, hole cards never appear in the public view before showdown, hole-card events are private, every phase change is valid, eliminated players hold no chips, and a completed hand has paid out its pot. It also asserts that the run produced enough eliminations and showdowns to be meaningful. Seeds are included in failure messages.

## 5.5b Betting Simulation

`tests/simulation/BettingSimulationTests.cpp` plays 600 seeded multi-street betting sequences (2–9 seats, all three structures, optional antes, random stacks). Each move is drawn at random from `legalActions()` and must be accepted by `apply()`, which keeps the two in agreement. After each step it checks chip conservation, that hand contributions equal the pot, no negative stacks, that zero-stack players are all-in, and that every round terminates. A second test checks that illegal moves are rejected without changing state.

## 5.5c CLI Tests

`tests/unit/cli/` tests the terminal layer without a terminal. `CliApplication` takes an `IPlayerInput` and an output stream, so scripted games run in memory. Covered: command parsing (including bad amounts), option parsing, rendering of narration and screens, whole scripted hands, and invalid input leaving the engine untouched. The privacy tests split the output at every screen clear and check that each turn screen shows exactly the cards of the player who was handed the device, that the screen before it (the hand-over prompt) shows no cards, that a hand won by folding reveals nothing, and that a new hand starts with a hand-over even when the same player acts first again.

## 5.5d Predefined Game Scenarios

`tests/unit/engine/GameScenarioTests.cpp` plays complete hands with every card fixed. `tests/fixtures/StackedRandomProvider.hpp` is a random provider that makes `Deck::shuffle` produce a requested deck: it replays the Fisher-Yates shuffle backwards and checks the bounds it is asked for, so a change to the shuffle fails loudly. `handDeck(holesBySeat, board, dealerSeat)` builds the top of a deck in dealing order with filler burn cards. Each scenario states in a comment how its expected payout is computed by hand. This is the one place deterministic outcomes are asserted; the engine and simulation tests use seeded random shuffles.

## 5.5e Five-Card Draw Tests

`DrawScenarioTests.cpp` uses `drawDeck(...)` from the stacked-deck fixture to fix every dealt and replacement card, covering: a full hand with a draw and two rounds, standing pat, draw order, every rejected exchange (state unchanged), configurable limit (0 and 5), private replacement events, early fold-out, folded players skipped, an all-in player drawing with the second round skipped, 9-player stock exhaustion with muck reshuffle (25 seeds), and the small/big bet sizes. `DrawSimulationTests.cpp` plays 300 seeded sessions (2-9 players, random limits and random discards) checking chip conservation, unique cards, five cards per hand and phase order.

## 5.5f Web Adapter and Client Tests

`tests/unit/web/WebApiTests.cpp` calls `WebApi::handle` directly (no sockets): game creation and its validation, token authentication on every endpoint, private-card isolation between seats (a seat's response never contains another seat's card), legal-actions only for the player to act, the `since` event cursor, whole hands for Hold'em and Five-Card Draw through the API, rejected actions that leave state unchanged, and session end. `interfaces/gui` has Vitest unit tests for the client's pure logic (card parsing, amount clamping, event narration, error messages): `cd interfaces/gui && npm test`. The CI job `web-client` runs them and the production build. The full browser flow was checked by driving headless Chrome against the real server; that script is not part of the repository.

## 5.6 Exhaustive Count Verification

The evaluator classifies all 2,598,960 five-card hands, and the totals must equal the exact combinatorial counts: 1,302,540 high card, 1,098,240 one pair, 123,552 two pair, 54,912 three of a kind, 10,200 straight, 5,108 flush, 3,744 full house, 624 four of a kind, and 40 straight flushes (of which 4 are royal flushes). These numbers come from combinatorics, not from the implementation, so the test is an independent oracle (`HandEvaluatorExhaustiveTests.cpp`).

Seeded randomized tests additionally check antisymmetry, transitivity, independence from card order, and that the best of seven cards is never beaten by any five-card subset.

---

# 6. Variant-Specific Testing

## 6.1 Texas Hold'em Tests

**Component:** TexasHoldemRules

Required scenarios:

1. Two private cards are distributed to each player.
2. Three cards are revealed during the flop.
3. One card is revealed during the turn.
4. One card is revealed during the river.
5. Correct betting phases are followed.
6. Players can use both private cards.
7. Players can use one private card.
8. Players can use zero private cards.
9. Best five-card combination is selected.
10. Showdown identifies the correct winner.

### Important Test

A player holding two weak private cards must still be allowed to win using the five community cards if those cards provide the best available hand.

## 6.2 Omaha Tests

**Component:** OmahaRules

Required scenarios:

1. Four private cards are distributed.
2. Five community cards are revealed.
3. Exactly two private cards are selected.
4. Exactly three community cards are selected.
5. Invalid selection combinations are rejected.
6. Best legal five-card combination is selected.
7. Pot-Limit betting is enforced.
8. Showdown produces correct results.

### Critical Regression Test

Construct a scenario where a player has a stronger-looking five-card combination using three private cards.

The evaluator must reject that combination and select the best legal combination using exactly two private cards and three community cards.

## 6.3 Five-Card Draw Tests

**Component:** FiveCardDrawRules

Required scenarios:

1. Five private cards are distributed.
2. Players can retain all five cards.
3. Players can discard one card.
4. Players can discard multiple cards.
5. Players cannot exceed the configured draw limit.
6. Replacement cards come from the undealt deck.
7. Discarded cards cannot be reused.
8. Final hand evaluation is correct.
9. Betting phases execute in the correct order.
10. Stock exhaustion reshuffles the muck and never produces a duplicate card (D-08).

---

# 7. Betting Engine Testing

**Component:** BettingEngine

Betting tests must validate both legal and illegal actions.

## 7.1 Basic Action Tests

| Test ID | Action                   | Expected Result                               |
| ------- | ------------------------ | --------------------------------------------- |
| BE-001  | Fold                     | Player becomes folded                         |
| BE-002  | Check when permitted     | Action accepted                               |
| BE-003  | Check when facing a bet  | Action rejected                               |
| BE-004  | Call correct amount      | Action accepted                               |
| BE-005  | Bet when no wager exists | Action accepted                               |
| BE-006  | Raise legally            | Action accepted                               |
| BE-007  | Raise below minimum      | Action rejected unless permitted short all-in |
| BE-008  | Bet beyond chip balance  | Action rejected or converted to valid all-in  |
| BE-009  | All-in                   | Remaining chips committed                     |
| BE-010  | Act after folding        | Action rejected                               |

## 7.2 No-Limit Tests

- Player can make a legal opening bet.
- Player can raise within available chips.
- Minimum raise is enforced.
- Maximum wager cannot exceed available chips.
- Short all-in raises are handled correctly.
- Betting reopening rules are enforced.

## 7.3 Pot-Limit Tests

- Opening bet is restricted by the pot.
- Maximum raise is calculated correctly.
- Call amount is included in maximum raise calculation.
- Player chip balance is respected.
- Pot-Limit Omaha calculations are validated.

## 7.4 Fixed-Limit Tests

- Correct betting increments are used.
- Small and big betting rounds use configured amounts.
- Maximum raise count is respected when configured.
- Invalid betting increments are rejected.

## 7.5 Betting Round Completion Tests

- All players have acted.
- All required contributions are matched.
- Folded players are excluded.
- All-in players do not need further actions.
- Outstanding raises prevent premature round completion.
- A single remaining player ends the hand.
- The big blind has the option to raise when everyone calls.
- An all-in for less than the big blind does not reduce the amount to call.

## 7.6 Short All-In Tests

Short all-in situations must receive dedicated tests.

The engine must correctly distinguish:

- A full raise.
- A short all-in raise.
- Multiple short all-ins.
- A cumulative increase that reopens betting.
- A cumulative increase that does not reopen betting.

These tests must follow the applicable betting rules and maintain the correct minimum raise increment.

---

# 8. Pot Management Testing

**Component:** PotManager

## 8.1 Main Pot Tests

- All players contribute equal amounts.
- A single player wins.
- Multiple players tie.
- Pot amount matches total contributions.

## 8.2 Side Pot Tests

Use predefined contribution scenarios.

### Scenario A

| Player | Contribution |
| ------ | -----------: |
| A      |          100 |
| B      |          200 |
| C      |          300 |

Expected:

- Main pot: 300.
- Side pot 1: 200.
- Side pot 2: 100.
- Total: 600.

### Scenario B

| Player | Contribution |
| ------ | -----------: |
| A      |          100 |
| B      |          100 |
| C      |          300 |
| D      |          300 |

Expected:

- Main pot: 400.
- Side pot: 400.
- Total: 800.

### Scenario C

A player folds after contributing chips.

Expected:

- Their contribution remains in the pot.
- They are excluded from winner eligibility.

## 8.3 Uncalled Bet Tests

- A player's unmatched excess is returned.
- Returned chips are excluded from the pot.
- Total chip accounting remains correct.

## 8.4 Split Pot Tests

- Two players tie.
- Three players tie.
- Main pot is split.
- Side pot is split independently.
- Odd chip distribution follows the documented dealer-relative rule.

## 8.5 Chip Conservation Tests

Every completed hand must satisfy:

Total chips before settlement = Total chips after settlement.

This rule must be tested across:

- Ordinary betting.
- All-in situations.
- Multiple side pots.
- Folded contributions.
- Split pots.
- Uncalled bets.

---

# 9. Game State Testing

**Components:** GameEngine (phase transition table)

## 9.1 State Transition Tests

Verify valid transitions for each variant.

Texas Hold'em:

Starting → Dealing → Pre-Flop → Flop → Turn → River → Showdown → Settlement → Completed.

Omaha:

Starting → Dealing → Pre-Flop → Flop → Turn → River → Showdown → Settlement → Completed.

Five-Card Draw:

Starting → Dealing → First Betting Round → Draw → Second Betting Round → Showdown → Settlement → Completed.

## 9.2 Invalid Transition Tests

- Showdown cannot occur before the required game phase.
- River cannot precede flop.
- A completed hand cannot accept further betting actions.
- Invalid variant-specific phases must be rejected.

## 9.3 Early Termination Tests

- Every player except one folds.
- Remaining player wins automatically.
- Showdown is skipped.
- Pot settlement occurs correctly.

## 9.4 All-In Progression Tests

- All remaining players become all-in.
- No further betting occurs.
- Remaining community cards are revealed.
- Showdown is performed.
- Applicable pots are distributed.

---

# 10. Player and Turn Management Testing

**Components:** Player and TurnManager

Required scenarios:

- Two-player game.
- Three-player game.
- Nine-player game.
- Dealer rotation.
- Heads-up dealer rules.
- Small blind position.
- Big blind position.
- Player folding.
- Player all-in.
- Player elimination.
- Player sitting out.
- Moving button after an elimination (D-07).
- Player leaving between hands.

The turn manager must never assign a turn to a folded or all-in player.

---

# 11. Integration Testing

Integration tests validate communication between multiple components.

## 11.1 Card and Deck Integration

Verify:

- Deck initializes correctly.
- Cards are distributed.
- Duplicate cards are prevented.
- Remaining deck count is correct.

## 11.2 Player and Betting Integration

Verify:

- Betting action deducts chips.
- Player contribution is updated.
- Player status is updated.
- Invalid actions do not modify player balances.

## 11.3 Betting and Pot Integration

Verify:

- Valid contributions enter the pot.
- All-in contributions create correct eligibility boundaries.
- Side pots are calculated correctly.
- Uncalled contributions are returned.

## 11.4 Evaluator and Settlement Integration

Verify:

- Eligible players are evaluated.
- Correct winners are identified.
- Each pot is settled independently.
- Split pots are distributed correctly.

## 11.5 Application and Engine Integration

Verify:

- Game creation.
- Player registration.
- Variant selection.
- Player action submission.
- Game-state retrieval.
- Player-specific private information.
- Game completion.

---

# 12. Complete Game Scenario Testing

The following scenarios should be automated.

| Test ID | Scenario                      | Expected Result                 |
| ------- | ----------------------------- | ------------------------------- |
| SYS-001 | Two-player Texas Hold'em      | Complete game                   |
| SYS-002 | Nine-player Texas Hold'em     | Complete game                   |
| SYS-003 | Two-player Omaha              | Correct evaluation              |
| SYS-004 | Nine-player Omaha             | Correct game flow               |
| SYS-005 | Five-Card Draw                | Correct draw phase              |
| SYS-006 | Everyone folds except one     | Automatic winner                |
| SYS-007 | Two players tie               | Split pot                       |
| SYS-008 | One player goes all-in        | Correct settlement              |
| SYS-009 | Multiple players go all-in    | Correct side pots               |
| SYS-010 | Player has insufficient chips | Valid all-in behavior           |
| SYS-011 | All remaining players all-in  | Automatic runout                |
| SYS-012 | Dealer rotation               | Correct next dealer             |
| SYS-013 | Invalid betting action        | Rejected without state mutation |
| SYS-014 | Repeated hands                | Consistent chip accounting      |

---

# 13. Randomized Invariant Testing

Seeded randomized tests (plain GoogleTest loops with recorded seeds, no separate property-testing framework) validate general rules across many generated scenarios.

The objective is to identify bugs that may not appear in manually designed examples.

## 13.1 Deck Properties

For every generated valid deck:

- Card count equals 52.
- All cards are unique.
- All four suits exist.
- Every rank appears four times.

## 13.2 Distribution Properties

For valid game configurations:

- No player receives duplicate cards.
- No card appears in multiple locations.
- Total distributed and undealt cards do not exceed 52.
- Distribution follows the selected variant.

## 13.3 Hand Evaluation Properties

- Hand categories follow the ranking hierarchy.
- Hand comparison is antisymmetric.
- Equal hands compare equally.
- A hand must not contain cards unavailable to the player.
- Evaluation must not mutate its input cards.

## 13.4 Betting Properties

- Chip balances never become negative.
- Invalid actions do not change state.
- A player's committed chips cannot exceed their balance.
- Folded players cannot make additional actions.
- All-in players cannot contribute additional chips.

## 13.5 Pot Properties

- Total pot value equals valid contributions after uncalled-bet returns.
- Pot eligibility contains only eligible non-folded players.
- Total distributed winnings equal total settled pot value.
- No player receives winnings from an ineligible pot.

## 13.6 Game State Properties

- Every state transition is valid.
- A completed hand cannot return to a betting phase.
- Only eligible players can act.
- A hand cannot be settled twice.

---

# 14. Randomized Game Simulation

## 14.1 Purpose

Automated simulation will run complete games without requiring human interaction.

This is important for detecting:

- Deadlocks.
- Incorrect turn sequences.
- Incorrect betting calculations.
- Invalid state transitions.
- Incorrect pot distribution.
- Chip accounting errors.

## 14.2 Simulation Configurations

Test combinations should include:

| Configuration | Description                 |
| ------------- | --------------------------- |
| Simulation A  | Two players, Texas Hold'em  |
| Simulation B  | Six players, Texas Hold'em  |
| Simulation C  | Nine players, Texas Hold'em |
| Simulation D  | Two players, Omaha          |
| Simulation E  | Nine players, Omaha         |
| Simulation F  | Six players, Five-Card Draw |

## 14.3 Randomized Player Behavior

Simulated players should use different legal action strategies:

- Conservative.
- Aggressive.
- Random legal action.
- Check/call oriented.
- All-in oriented.

The simulation must not generate invalid actions and treat them as successful.

## 14.4 Simulation Metrics

Record:

- Number of hands completed.
- Number of betting rounds.
- Number of showdowns.
- Number of folds.
- Number of all-ins.
- Number of side pots.
- Number of split pots.
- Number of invalid engine states.
- Number of failed invariants.

## 14.5 Reproducibility

Every simulation run must record its random seed.

A failing simulation must be reproducible using the same seed and configuration.

---

# 15. Regression Testing

Regression tests must be maintained for previously discovered bugs.

When a defect is identified:

1. Create a test reproducing the defect.
2. Verify the test fails against the defective behavior.
3. Fix the implementation.
4. Verify the new test passes.
5. Run the complete regression suite.

Important regression areas:

- Ace-low straight.
- Omaha card selection.
- Short all-in raise.
- Multiple side pots.
- Folded player eligibility.
- Odd-chip distribution.
- Heads-up turn order.
- Dealer rotation.
- Duplicate card distribution.
- Incorrect chip settlement.

---

# 16. Security and Memory Testing

## 16.1 Memory Safety

Use sanitizers and memory-analysis tools to detect:

- Memory leaks.
- Invalid memory access.
- Use-after-free.
- Buffer overflow.
- Double deletion.
- Undefined behavior.

## 16.2 Game Information Privacy

Verify:

- A player cannot access another player's private cards.
- Public game views do not expose private hands.
- Private cards are available only to authorized player views.
- Folded players' private cards are not unnecessarily exposed.
- The CLI shows private cards only after the pass-to-player prompt (D-10).

## 16.3 Input Validation

Test:

- Invalid player identifiers.
- Invalid betting amounts.
- Invalid player counts.
- Malformed player actions.
- Out-of-range configuration values.
- Duplicate player registration.

---

# 17. Test Coverage Requirements

Coverage is an indicator of test completeness, not proof of correctness.

Initial targets (guidelines, not release gates):

| Coverage Type                    |                 Target |
| -------------------------------- | ---------------------: |
| Hand evaluator                   | 100% of critical logic |
| Betting engine and pot manager   |                    90% |
| Domain, rules, and game engine   |                    90% |
| Overall project                  |                    80% |

Critical betting and hand-evaluation branches must receive explicit tests.

Coverage percentages should not justify omitting edge-case tests.

---

# 18. Continuous Integration

Every code change should trigger automated validation.

## 18.1 CI Pipeline

The pipeline should execute:

1. Repository checkout.
2. Dependency installation.
3. CMake configuration.
4. Compilation.
5. Unit tests.
6. Integration tests.
7. Static analysis.
8. Sanitizer tests where supported.
9. Coverage reporting.

## 18.2 Build Configurations

At minimum:

- Debug.
- Release.

Debug builds should prioritize diagnostics.

Release builds should validate optimized behavior.

## 18.3 CI Acceptance

A change should not be accepted when:

- Compilation fails.
- Unit tests fail.
- Critical integration tests fail.
- Game invariants are violated.
- New memory-safety defects are detected.

---

# 19. Test Organization

The test directory should follow this structure:

    tests/
    │
    ├── unit/
    │   ├── domain/
    │   │   ├── CardTests
    │   │   ├── DeckTests
    │   │   ├── HandTests
    │   │   ├── PlayerTests
    │   │   └── PotTests
    │   │
    │   ├── evaluation/
    │   │   ├── HandEvaluatorTests
    │   │   └── HandComparatorTests
    │   │
    │   ├── engine/
    │   │   ├── BettingEngineTests
    │   │   ├── PotManagerTests
    │   │   ├── TurnManagerTests
    │   │   └── GameEnginePhaseTests
    │   │
    │   └── rules/
    │       ├── TexasHoldemTests
    │       ├── OmahaTests
    │       └── FiveCardDrawTests
    │
    ├── integration/
    │   ├── CardDistributionTests
    │   ├── BettingIntegrationTests
    │   ├── PotSettlementTests
    │   ├── GameLifecycleTests
    │   └── ApplicationServiceTests
    │
    ├── simulation/
    │   ├── GameSimulationTests
    │   ├── ChipConservationTests
    │   └── RandomizedScenarioTests
    │
    └── fixtures/
        ├── TestCards
        ├── TestPlayers
        ├── TestGames
        └── TestConfigurations

---

# 20. Testing Acceptance Criteria

The testing system is considered ready when:

1. All domain components have unit tests.
2. All nine poker hand categories are covered.
3. All relevant hand tie-breakers are tested.
4. Ace-low straights are handled correctly.
5. Omaha card-selection restrictions are tested.
6. Betting structures have dedicated tests.
7. All-in situations are tested.
8. Side pots are tested independently.
9. Chip conservation is verified.
10. Game-state transitions are validated.
11. All three poker variants pass integration tests.
12. Randomized simulations complete without invariant violations.
13. Regression tests pass.
14. CI validates every change.

---

# 21. Definition of Done

A component is considered complete only when:

- Its documented responsibilities are implemented.
- Its public behavior is tested.
- Its invalid inputs are tested.
- Its edge cases are tested.
- Its integration behavior is verified.
- No known critical defects remain.
- Relevant documentation is updated.

A game variant is complete only when its complete game lifecycle has passed integration and simulation testing.

---

# 22. Final Testing Principle

A poker game engine must be correct even in unusual situations.

The application should not be considered reliable merely because ordinary games appear to work.

Every card, betting operation, state transition, pot calculation, and winner determination must preserve the rules and invariants defined in the project documentation.

**Correctness, reproducibility, and chip accounting integrity take priority over implementation speed.**

---

**End of TESTING_STRATEGY.md**
