> **ARCHIVED – historical document.** Superseded by `docs/DECISIONS.md` and the updated canonical documents. Do not use as a source of truth.

# SPECIFICATION_REVIEW\.md

# Poker Game Engine — Specification Consistency Review

**Document type:** Architecture and game-rules review
**Status:** Proposed baseline — pending final confirmation
**Scope:** Review of the existing poker project documentation
**Implementation status:** Documentation phase; no C++ implementation yet

---

## 1. Purpose

This document reviews the consistency of the following project specifications:

1. `GAME_DESIGN.md`
2. `ARCHITECTURE.md`
3. `GAME_RULES.md`
4. `CLASS_DESIGN.md`
5. `TESTING_STRATEGY.md`
6. `DEVELOPMENT_ROADMAP.md`
7. `AGENTS.md`

The objective is to ensure that all documents describe the same system before implementation begins.

This review focuses on:

- Architectural responsibilities.
- Poker rule consistency.
- Variant-specific configurations.
- Betting and pot calculations.
- Game-state management.
- Card dealing and randomness.
- Testing requirements.
- Development dependencies.

This document does not replace the existing specifications. It establishes the decisions and changes that should be reflected in them.

---

## 2. Project Baseline

The following requirements are already established.

| Area                         | Decision                                                   |
| ---------------------------- | ---------------------------------------------------------- |
| Language                     | Modern C++                                                 |
| Standard                     | C++17 or C++20                                             |
| Build system                 | CMake                                                      |
| Number of players            | 2–9                                                        |
| Game variants                | Multiple                                                   |
| Initial variants             | Texas Hold'em, Omaha, Five-Card Draw                       |
| Interface                    | CLI and GUI                                                |
| Initial multiplayer          | Local multiplayer                                          |
| Future multiplayer           | Network multiplayer                                        |
| Primary objective            | Learn C++ and build a production-quality extensible engine |
| Initial development priority | Core engine and CLI                                        |
| Testing                      | Automated unit and integration testing                     |

The project must keep the game engine independent of its user interface.

The same engine should eventually support CLI, GUI, automated simulations, and network multiplayer.

---

## 3. Canonical Architecture Responsibilities

The existing architecture is sound in principle, but a few responsibilities need clearer boundaries.

### 3.1 GameEngine

**Layer:** Core engine

The GameEngine is responsible for coordinating the actual execution of a poker game.

Responsibilities:

- Start a game.
- Initialize game state.
- Coordinate dealing.
- Advance game phases.
- Coordinate betting rounds.
- Trigger showdown.
- Coordinate hand settlement.
- Determine when a hand or game is complete.

The GameEngine should not directly handle terminal input, GUI rendering, or network communication.

### 3.2 GameController

**Layer:** Application

The GameController translates application-level requests into engine operations.

Responsibilities:

- Receive player actions from the application interface.
- Validate that requests are addressed to the correct session and player.
- Forward actions to the engine.
- Return results and relevant state updates.
- Coordinate application workflows.

It must not independently implement poker betting rules.

**Important distinction:**

- GameEngine executes and coordinates game rules.
- GameController coordinates application requests.

This avoids duplicating game logic.

### 3.3 GameState

GameState represents the current state of a game.

It contains information such as:

- Players.
- Current phase.
- Dealer position.
- Community cards.
- Current betting round.
- Pots.
- Current player.
- Hand number.
- Game configuration.

GameState should not expose unrestricted mutable access.

Changes should occur through controlled engine operations so that game invariants cannot be bypassed accidentally.

### 3.4 BettingEngine

The BettingEngine is responsible for:

- Validating betting actions.
- Checking legal actions.
- Processing bets and raises.
- Tracking player contributions.
- Tracking the current bet.
- Enforcing minimum raise rules.
- Handling all-in actions.
- Determining when a betting round is complete.

It should be independent of CLI and GUI implementations.

### 3.5 BettingRound

BettingRound represents the state of one betting round.

It should hold information such as:

- Current bet.
- Minimum raise increment.
- Players who have acted.
- Players who still need to act.
- Whether betting is complete.
- Betting structure.

The BettingEngine owns the logic for changing this state.

Avoid implementing the same betting rules in both BettingRound and BettingEngine.

### 3.6 PotManager

PotManager is responsible for:

- Recording contributions.
- Calculating the main pot.
- Calculating side pots.
- Determining eligible players for each pot.
- Supporting split-pot settlement.
- Preserving chip conservation.

It should not decide whether a player is allowed to raise or call. That belongs to BettingEngine.

### 3.7 HandEvaluator

HandEvaluator evaluates poker hands.

It should:

- Identify the hand category.
- Calculate tie-break information.
- Compare hand strengths.
- Support best-five-card evaluation.

Variant-specific card selection should be handled by the relevant variant rules.

For example, Omaha requires exactly two private cards and exactly three community cards. The evaluator should not independently decide that rule.

### 3.8 Variant Rules

Each poker variant should implement a common rules contract.

The rules implementation controls:

- Number of private cards.
- Community-card requirements.
- Dealing sequence.
- Betting phases.
- Showdown card-selection restrictions.
- Draw rules where applicable.
- Supported betting structures.

Recommended initial implementations:

- TexasHoldemRules
- OmahaRules
- FiveCardDrawRules

### 3.9 Dealer Components

Clarify the distinction between two responsibilities:

**DealerManager**

- Tracks the dealer button.
- Determines small blind and big blind positions.
- Determines player positions.
- Advances the button between hands.

**CardDealer**

- Deals private cards.
- Deals community cards.
- Handles burn cards when required.
- Performs card replacement during draw games.

The dealer position and card-dealing mechanism are separate concerns.

### 3.10 GameSession

GameSession manages the lifetime of a particular game session.

It may contain:

- Session identifier.
- Game configuration.
- Participating players.
- Current game state.
- Session status.

It should not implement betting or hand evaluation rules.

---

## 4. Canonical Variant Configuration

The project should support multiple variants without making every possible betting structure mandatory for every variant.

Each variant should declare its supported betting structures.

### 4.1 Proposed initial configurations

| Variant        | Private cards | Community cards | Initial betting structure |
| -------------- | ------------: | --------------: | ------------------------- |
| Texas Hold'em  |             2 |               5 | No-Limit                  |
| Omaha          |             4 |               5 | Pot-Limit                 |
| Five-Card Draw |             5 |            None | Fixed-Limit               |

These are initial project defaults, not universal poker rules.

### 4.2 Texas Hold'em

Initial configuration:

- Two private cards per player.
- Five community cards.
- Pre-flop.
- Flop.
- Turn.
- River.
- Showdown.
- No-Limit betting.

Players form their best five-card hand using any combination of private and community cards.

### 4.3 Omaha

Initial configuration:

- Four private cards per player.
- Five community cards.
- Pot-Limit Omaha.
- Pre-flop, flop, turn, river, and showdown.

**Mandatory rule:**

A valid Omaha hand must use exactly:

- Two private cards.
- Three community cards.

This restriction must be enforced by variant rules and covered by dedicated tests.

### 4.4 Five-Card Draw

Initial configuration:

- Five private cards.
- One initial betting round.
- A draw phase.
- A subsequent betting round.
- Showdown.

Players may replace cards according to the configured draw limit.

The proposed default is a maximum of three replacement cards per player.

This should remain configurable because different Five-Card Draw formats use different draw restrictions.

### 4.5 Unsupported configurations

A variant must reject an unsupported betting structure.

For example, the application should not silently accept a betting configuration that the selected variant does not implement.

Configuration validation should happen before a hand starts.

---

## 5. Betting Rules Consistency

Betting is one of the most important areas to standardize because small inconsistencies can cause significant errors.

### 5.1 Common actions

The engine should support:

- Fold.
- Check.
- Call.
- Bet.
- Raise.
- All-in.

The availability of an action depends on the current game state.

### 5.2 No-Limit

In No-Limit:

- A player may bet up to their available chips.
- A player may raise up to their available chips.
- Minimum bet and raise requirements still apply.
- All-in actions may create side pots.

### 5.3 Pot-Limit

The pot-limit calculation must be explicitly defined.

**Proposed calculation:**

Maximum raise increment = pot before the player's call + twice the amount required to call.

Equivalent interpretation:

1. Determine the amount required to call.
2. Add that call amount to the pot.
3. The player may then raise by up to the resulting pot amount.

Example:

| Item                          | Chips |
| ----------------------------- | ----: |
| Pot before action             |   100 |
| Amount required to call       |    20 |
| Pot after hypothetical call   |   120 |
| Maximum raise increment       |   120 |
| Total additional contribution |   140 |

The distinction between the raise increment and total contribution must be maintained.

The player's available stack and any applicable minimum-raise rules still apply.

### 5.4 Fixed-Limit

Fixed-Limit uses predetermined bet and raise increments.

The configuration must define:

- Small bet.
- Big bet.
- Which betting rounds use each increment.
- Maximum number of full bets or raises per round.
- Whether a cap changes in heads-up situations.

**Proposed approach:** Make the raise cap configurable rather than hardcoding one universal value.

A four-full-bet cap may be used as an initial example configuration, but it should not be treated as a universal rule.

### 5.5 Minimum raise

The minimum raise increment is normally based on the previous full bet or raise increment.

For example:

- Current bet: 100.
- Previous full raise increment: 50.
- Minimum legal raise increment: 50.
- New total bet level after a minimum raise: 150.

The engine must distinguish:

- The amount required to call.
- The raise increment.
- The player's total contribution during the action.
- The resulting total bet level.

These values must not be mixed.

### 5.6 Short all-in and reopening betting

A short all-in is an all-in raise that is smaller than a full legal raise increment.

Recommended baseline:

- A short all-in does not automatically reopen betting for a player who has already acted.
- A player who has not yet acted must still be given the opportunity to respond to the current bet.
- Multiple short all-ins may cumulatively satisfy reopening requirements under some poker rule sets.

**Important:** Cumulative reopening rules differ across poker implementations and venues.

The project should select and document one explicit rule model before the betting engine is implemented.

Do not assume that a single short all-in and multiple short all-ins have identical effects.

---

## 6. Pot and Settlement Rules

### 6.1 Main pot

The main pot contains contributions that every eligible contributing player has matched.

### 6.2 Side pots

When players have different all-in contribution amounts, the engine must create side pots.

Example:

| Player   | Contribution |
| -------- | -----------: |
| Player A |          100 |
| Player B |          200 |
| Player C |          300 |

Result:

| Pot        |  Amount | Eligible players |
| ---------- | ------: | ---------------- |
| Main pot   |     300 | A, B, C          |
| Side pot 1 |     200 | B, C             |
| Side pot 2 |     100 | C                |
| **Total**  | **600** |                  |

A folded player may have contributed chips to a pot but cannot win it.

Eligibility must be calculated separately for each pot.

### 6.3 Uncalled excess

An unmatched contribution must be returned to the player when it cannot be matched by another eligible contribution.

The engine must not incorrectly treat an uncalled excess as money won from other players.

### 6.4 Tied pots

When eligible players have equivalent hand strengths, the pot is divided equally.

### 6.5 Odd chips

Proposed baseline:

The odd chip is awarded clockwise from the dealer button to the first eligible winner.

This rule must be applied independently to each main or side pot that is split.

The engine must not use suit ranking to resolve tied poker hands.

### 6.6 Chip conservation

At all times:

Total chips before a hand = total chips after settlement.

This invariant must be tested across:

- Normal wins.
- Ties.
- Side pots.
- Folded contributions.
- All-in situations.
- Uncalled excess returns.

---

## 7. Five-Card Draw Rule Clarifications

The existing design needs a more precise description of the draw phase.

### 7.1 Proposed draw sequence

1. Deal five private cards to each active player.
2. Conduct the first betting round.
3. Enter the draw phase.
4. Each eligible player chooses cards to discard.
5. Replace discarded cards.
6. Conduct the next betting round.
7. Proceed to showdown.

### 7.2 Draw restrictions

The initial configuration should define:

- Maximum replacement cards.
- Whether a player may replace zero cards.
- Whether all five cards may be replaced.
- Whether replacement is limited by available deck cards.

Proposed initial setting:

- Maximum three replacement cards.
- Zero replacement cards is allowed.
- Replacement cards come from the remaining deck.

### 7.3 Card availability

The implementation must handle the case where the deck does not contain enough cards to satisfy every requested replacement.

The engine must not generate duplicate cards or draw nonexistent cards.

A clear error or rule-defined fallback must be specified before implementation.

### 7.4 Privacy

In multiplayer draw poker, a player's discarded cards and draw selections should not be visible to other players unless the selected game rules explicitly permit disclosure.

The interface must not leak private draw information.

---

## 8. Randomness and Card Dealing

Randomness should be separated from the game logic.

### 8.1 Random provider abstraction

Introduce an injectable random provider responsible for shuffling.

The production implementation should use a properly seeded random-number generator.

### 8.2 Testing

Tests should support:

- Predetermined card sequences.
- Deterministic shuffle seeds.
- Reproducible simulations.

This is important for reproducing failed game scenarios.

### 8.3 Simulation

Simulation runs should allow the seed to be configured and recorded.

A failing simulation should be reproducible using its recorded seed and configuration.

### 8.4 Security consideration

A deterministic random seed is useful for development and testing, but it should not be considered suitable for secure online poker.

If real-money or adversarial online play is ever considered, randomness and security require a separate design and threat assessment.

---

## 9. Hand Evaluation Boundaries

Hand evaluation should be divided into two responsibilities.

### 9.1 Variant card selection

The variant rules determine which combinations of private and community cards are legal.

Examples:

- Texas Hold'em: Any valid five-card combination from available cards.
- Omaha: Exactly two private cards and three community cards.
- Five-Card Draw: The five private cards held after the draw.

### 9.2 Hand ranking

HandEvaluator evaluates a valid five-card combination.

It determines:

1. High card.
2. One pair.
3. Two pair.
4. Three of a kind.
5. Straight.
6. Flush.
7. Full house.
8. Four of a kind.
9. Straight flush.
10. Royal flush, if represented as a named category rather than a straight-flush subtype.

The project should select one consistent representation for royal flush.

### 9.3 Comparison

HandComparator compares evaluation results using:

- Category.
- Primary rank.
- Secondary rank.
- Remaining kickers.

Suits must not be used to break ties.

---

## 10. Game Lifecycle

The lifecycle should be defined consistently across the architecture and game design documents.

Proposed generic lifecycle:

1. SessionCreated
2. PlayersRegistered
3. ConfigurationValidated
4. HandInitialized
5. BlindsPosted, where applicable
6. CardsDealt
7. BettingRound
8. VariantSpecificAction, where applicable
9. Showdown
10. PotSettlement
11. HandCompleted
12. NextHand or SessionCompleted

The lifecycle is variant-dependent.

For example, Five-Card Draw has a draw phase, while Hold'em and Omaha have community-card dealing phases.

The GameEngine coordinates the lifecycle, while variant rules define the legal phases and transitions.

---

## 11. Development Roadmap Dependency Corrections

The development roadmap should follow the actual dependencies between components.

Recommended sequence:

### Phase 0 — Project Foundation

- Repository.
- CMake.
- Documentation.
- Test framework.
- CI foundation.

### Phase 1 — Domain Layer

- Card.
- Deck.
- Hand.
- Player.
- ChipAmount.
- Core enums and value objects.

### Phase 2 — Hand Evaluation

- Five-card evaluator.
- Hand comparator.
- Best-five-card selection.
- Evaluator tests.

### Phase 3 — Game State and Core Orchestration

- GameState.
- GameEngine.
- Game phases.
- Player positions.
- Turn management.

### Phase 4 — Betting Engine

- Betting actions.
- Legal action validation.
- Minimum raises.
- All-in.
- Betting-round completion.

### Phase 5 — Pot Management and Settlement

- Contributions.
- Main pot.
- Side pots.
- Split pots.
- Uncalled excess.
- Chip conservation.

### Phase 6 — Texas Hold'em

- Variant rules.
- Dealing.
- Betting phases.
- Showdown.
- Complete hand scenarios.

### Phase 7 — CLI

- Player input.
- Game display.
- Action feedback.
- Error messages.

### Phase 8 — Omaha

- Four private cards.
- Exactly two private plus three community cards.
- Pot-limit betting.
- Variant-specific tests.

### Phase 9 — Five-Card Draw

- Draw phase.
- Replacement cards.
- Fixed-limit configuration.
- Variant-specific tests.

### Phase 10 — GUI

- Interface design.
- Shared application services.
- Game-state presentation.
- Player interaction.

### Phase 11 — Advanced Features

- AI opponents.
- Game statistics.
- Simulation.
- Replay.
- Additional poker variants.

### Phase 12 — Network Multiplayer

- Networking.
- Session synchronization.
- Authentication.
- Private information protection.
- Reconnection.
- Server authority.

The core engine must be usable without either CLI or GUI.

---

## 12. Documentation Updates Required

| Document               | Required changes                                                           |
| ---------------------- | -------------------------------------------------------------------------- |
| GAME_DESIGN.md         | Align variant configurations, lifecycle, and MVP scope                     |
| ARCHITECTURE.md        | Define GameEngine, GameController, GameState, and BettingEngine boundaries |
| GAME_RULES.md          | Specify betting formulas, short all-ins, draw rules, and odd-chip handling |
| CLASS_DESIGN.md        | Align class responsibilities and remove duplicated responsibilities        |
| TESTING_STRATEGY.md    | Add deterministic random tests and explicit rule-edge-case coverage        |
| DEVELOPMENT_ROADMAP.md | Correct phase dependencies and implementation order                        |
| AGENTS.md              | Add canonical architecture and rule invariants                             |

### Documentation ownership

Each document should have one primary responsibility:

- `GAME_DESIGN.md`: What the product is.
- `ARCHITECTURE.md`: How the system is structured.
- `GAME_RULES.md`: How poker is played.
- `CLASS_DESIGN.md`: What the classes represent.
- `TESTING_STRATEGY.md`: How correctness is verified.
- `DEVELOPMENT_ROADMAP.md`: What is built and when.
- `AGENTS.md`: How contributors and coding agents must work.

Avoid copying large sections between documents. Reference the canonical source instead.

---

## 13. Decisions Still Requiring Confirmation

The following items should be finalized before the affected implementation begins.

| ID   | Decision                         | Proposed direction                       | Status               |
| ---- | -------------------------------- | ---------------------------------------- | -------------------- |
| D-01 | C++ standard                     | C++20                                    | Proposed             |
| D-02 | Hold'em betting                  | No-Limit                                 | Proposed             |
| D-03 | Omaha betting                    | Pot-Limit                                | Proposed             |
| D-04 | Draw betting                     | Fixed-Limit                              | Proposed             |
| D-05 | Fixed-limit raise cap            | Configurable; example four full bets     | Proposed             |
| D-06 | Short all-in reopening           | Explicit cumulative reopening model      | Needs rule selection |
| D-07 | Odd-chip distribution            | Clockwise from dealer button             | Proposed             |
| D-08 | Five-Card Draw replacement limit | Three cards by default                   | Proposed             |
| D-09 | Royal flush representation       | Straight-flush subtype or named category | Needs selection      |
| D-10 | Local multiplayer                | Shared local session                     | Established          |
| D-11 | Network multiplayer              | Later phase                              | Established          |
| D-12 | GUI framework                    | Select during GUI planning               | Open                 |
| D-13 | Secure online randomness         | Separate future design                   | Deferred             |

These decisions should be updated in the relevant documents when finalized.

---

## 14. Consistency Acceptance Checklist

The specification is ready for implementation planning when all of the following are true.

### Architecture

- [x] GameEngine and GameController responsibilities are distinct.
- [x] GameState cannot be modified through unrestricted public access.
- [x] BettingEngine owns betting validation and processing.
- [x] PotManager owns pot calculation.
- [x] Variant rules own variant-specific constraints.
- [x] CLI and GUI use the same application services.
- [x] Randomness is injectable.

### Poker rules

- [x] Hold'em card selection is defined.
- [x] Omaha's exactly-two-plus-three rule is enforced.
- [x] Five-Card Draw replacement restrictions are defined.
- [x] Betting structures are configured per variant.
- [x] Pot-limit calculation is unambiguous.
- [x] Minimum raise rules are defined.
- [x] Short all-in reopening behavior is defined.
- [x] Side pots and folded contributions are handled.
- [x] Odd-chip distribution is defined.
- [x] Chip conservation is guaranteed.

### Testing

- [x] Every hand-ranking category has tests.
- [x] Tie-break rules have tests.
- [x] Variant-specific card-selection rules have tests.
- [x] Betting edge cases have tests.
- [x] Side pots have tests.
- [x] Randomized tests can be reproduced.
- [x] Full-hand integration tests are defined.

### Development

- [x] The roadmap respects component dependencies.
- [x] The MVP is clearly defined.
- [x] The initial CLI can operate without GUI dependencies.
- [x] Documentation is maintained alongside implementation.

---

## 15. Final Recommendation

The project should use a **hybrid object-oriented architecture with composition over inheritance**.

Keep the core engine independent of presentation, networking, and user input.

Do not attempt to implement every poker variant and every betting rule simultaneously.

Build a correct Texas Hold'em engine first, validate its architecture, and then add Omaha and Five-Card Draw using the same core components.

The most important engineering principle is:

> A poker variant should configure and extend the engine through explicit rules, not duplicate the entire game engine.

The documentation phase should be completed before C++ implementation begins.

**Next milestone:** Consolidate the project documentation, establish a root README, and prepare the implementation-ready project structure.
