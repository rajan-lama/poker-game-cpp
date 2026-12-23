# DEVELOPMENT_ROADMAP.md

# Modular Poker Game Engine – C++

**Document Version:** 1.0  
**Status:** Initial Development Plan  
**Language:** C++20  
**Build System:** CMake  
**Testing Framework:** GoogleTest

---

# 1. Purpose

This document defines the development roadmap for the modular poker game engine.

It establishes:

- Implementation phases.
- Development priorities.
- Component dependencies.
- Milestone deliverables.
- Testing requirements.
- Acceptance criteria.
- Future expansion plans.

Development must follow the architecture and specifications defined in:

- GAME_DESIGN.md
- ARCHITECTURE.md
- GAME_RULES.md
- CLASS_DESIGN.md
- TESTING_STRATEGY.md

The project will be developed incrementally. Every phase must produce a working and testable result.

# 2. Development Principles

The following principles must guide development:

1. Build the core engine before presentation interfaces.
2. Prefer composition over unnecessary inheritance.
3. Keep poker rules separate from application logic.
4. Use automated tests from the beginning.
5. Avoid premature optimization.
6. Keep components independently testable.
7. Preserve backward compatibility where practical.
8. Design for future variants without overengineering.
9. Use deterministic testing for game logic.
10. Keep public and private player information separate.

# 3. Technology Stack

| Technology       | Responsibility                         |
| ---------------- | -------------------------------------- |
| C++20            | Core language                          |
| CMake            | Build configuration                    |
| STL              | Standard data structures and utilities |
| GoogleTest       | Automated tests                        |
| CTest            | Test execution                         |
| Git              | Version control                        |
| GitHub Actions   | CI/CD                                  |
| clang-tidy       | Static analysis                        |
| AddressSanitizer | Memory diagnostics                     |
| Mermaid          | Architecture documentation             |

The initial implementation should avoid unnecessary external dependencies.

# 4. Development Phases

## Phase 0: Project Foundation

**Objective:** Establish the repository and development environment.

**Status:** Complete. Git repository, CMake project and presets (`debug`, `release`), core library, GoogleTest, sanitizer build (`-DPOKER_ENABLE_SANITIZERS=ON`), GitHub Actions CI (`.github/workflows/ci.yml`: Linux GCC and Clang, Linux release, macOS, and an ASan/UBSan job), `.clang-format` and `.editorconfig`. The code was also built and tested locally with GCC 15 / libstdc++ and in Release mode. Formatting is described but not enforced in CI because `clang-format` was not available to verify the configuration against the existing code; enforce it once the config has been checked.

### Tasks

- Create Git repository.
- Configure CMake.
- Establish source directory structure.
- Configure compiler standards.
- Integrate GoogleTest.
- Configure CTest.
- Add formatting conventions.
- Configure initial CI pipeline.
- Add project documentation.

### Deliverables

- Working CMake project.
- Initial build pipeline.
- Test execution environment.
- Repository documentation.

### Acceptance Criteria

- Project builds successfully.
- Test framework executes.
- CI validates a clean build.
- Directory structure follows ARCHITECTURE.md.

---

## Phase 1: Domain Layer

**Objective:** Implement fundamental poker entities.

**Status:** Complete. Implemented and unit-tested (also under ASan/UBSan): `Result<T, E>` (including `void`), `IRandomProvider`/`SeededRandomProvider`, `Suit`/`Rank`/`Card`, `Deck` (including `Deck::stacked`), `ChipAmount`, `Hand`, `PlayerId`, `HandStatus`/`SeatStatus`, `Player`, `GameConfig`.

### Components

1. Suit
2. Rank
3. Card
4. Deck
5. Hand
6. Player
7. ChipAmount
8. HandStatus and SeatStatus
9. Result<T, E>
10. IRandomProvider and SeededRandomProvider (stacked decks via `Deck::stacked`)
11. Game configuration

### Development Order

Card → Deck → Hand → Player → Configuration.

### Tasks

- Define card representation.
- Define rank and suit values.
- Implement card comparison.
- Implement deck initialization.
- Implement deck shuffling.
- Implement card drawing.
- Implement hand management.
- Implement player chip management.
- Implement player status management.

### Testing

- Card validation.
- Deck integrity.
- Duplicate card prevention.
- Hand operations.
- Player balance validation.

### Deliverables

A functioning domain model that can represent cards, decks, hands, and players.

### Acceptance Criteria

- Standard deck contains 52 unique cards.
- Card operations work correctly.
- Player balances remain valid.
- All domain unit tests pass.

---

## Phase 2: Hand Evaluation Engine

**Objective:** Determine the strength of poker hands.

**Status:** Complete. `HandCategory`, `HandEvaluationResult`, `HandEvaluator` (`evaluate`, `bestOf`, `bestOfCandidates`) and `HandComparator` are implemented and tested, including an exhaustive check of all 2,598,960 five-card hands against known counts. Omaha's two-plus-three candidate generation is part of the variant rules (Phase 8).
### Components

- HandEvaluator
- HandComparator
- HandEvaluationResult
- HandCategory
- Tie-break evaluation

### Tasks

- Implement hand category detection.
- Implement five-card hand evaluation.
- Implement ranking comparison.
- Implement kicker comparison.
- Implement Ace-low straight handling.
- Implement best-five-card selection.
- Support evaluation from larger card collections.

### Development Order

High Card → Pair → Two Pair → Three of a Kind → Straight → Flush → Full House → Four of a Kind → Straight Flush.

Royal Flush is not a separate category. It is an Ace-high Straight Flush with the display name "Royal Flush" (DECISIONS.md D-05).

### Testing

Use predefined card combinations for all hand categories and tie-break cases.

### Deliverables

A reliable standalone poker hand evaluator.

### Acceptance Criteria

- All hand rankings work.
- Tie-breakers work.
- Ace-low straight works.
- Identical hands compare equally.
- Evaluator does not modify input cards.

---

## Phase 3: Core Game Engine

**Objective:** Implement the shared poker game lifecycle.

**Status:** Complete (Hold'em, Omaha and, since Phase 9, Five-Card Draw lifecycles). Originally delivered fold-only with a caller-driven `advancePhase()`; Phase 5 replaced both with full betting and automatic progression.
### Components

- GameEngine
- GameState (private engine state plus public and player views)
- TurnManager
- DealerManager
- CardDealer
- PlayerAction
- GameEvent

### Tasks

- Initialize a game.
- Register players.
- Select dealer.
- Determine dealer and blind positions. Collecting blind and ante chips moves to Phase 4/5, because chips are tracked only by the betting/pot ledger (D-16).
- Distribute cards.
- Track game phases.
- Manage player turns.
- Define the PlayerAction type and the phase transition table.
- Manage showdown progression.
- Return game events from each engine operation.

### Testing

- Game initialization.
- Dealer rotation.
- Turn order.
- Player status transitions.
- Game-state transitions.
- Early hand termination.

### Deliverables

A basic game lifecycle without variant-specific betting or settlement complexity.

### Acceptance Criteria

- Players receive cards correctly.
- Turns follow the configured order.
- Out-of-turn actions are rejected (betting-legality validation is Phase 4).
- Game phases transition correctly.
- Early termination works.

---

## Phase 4: Betting Engine

**Objective:** Implement poker betting rules independently of presentation.

**Status:** Complete as a standalone component (No-Limit, Pot-Limit, Fixed-Limit, antes, blinds, short all-ins and reopening, `legalActions`). Integrated into `GameEngine` in Phase 5, together with the PotManager, so that chips are never taken from stacks without a settlement. `BettingRound`, `BettingAction` and `BettingResult` from the original component list are covered by `ActionKind`, `ActionOutcome` and `ActionError`.

### Components

- BettingEngine
- BettingRound
- BettingAction
- BettingResult
- BettingStructure

### Tasks

- Implement check.
- Implement call.
- Implement bet.
- Implement raise.
- Implement fold.
- Implement all-in.
- Track current wager.
- Track player contributions.
- Validate minimum raises.
- Handle short all-in raises.
- Determine betting-round completion.

### Betting Structures

1. No-Limit
2. Pot-Limit
3. Fixed-Limit

### Development Priority

First implement No-Limit, then Pot-Limit, then Fixed-Limit.

### Testing

- Legal and illegal actions.
- Minimum raise.
- Player chip limits.
- Short all-in.
- Betting reopening.
- Betting-round completion.

### Deliverables

A betting engine that can operate independently of CLI or GUI.

### Acceptance Criteria

- Legal actions are accepted.
- Illegal actions are rejected.
- Chip balances are correct.
- Betting rounds terminate correctly.
- All betting tests pass.

---

## Phase 5: Pot Management and Settlement

**Objective:** Correctly manage contributions, main pots, side pots, and winnings.

**Status:** Complete. `PotManager` (calculate, settle, pay) and `ShowdownEvaluator` are implemented; `GameEngine` now uses the BettingEngine, collects antes and blinds, runs betting rounds, runs the board out when nobody can bet, settles at showdown or when everyone folds, and eliminates busted players. There is no separate `SettlementManager` or `SidePot` class: pots are the `Pot` value type and settlement is `PotManager::settle`. Phase 3 and Phase 4 integration notes are resolved here; `advancePhase()` was removed from the public API.

### Components

- Pot
- PotManager
- SidePot
- SettlementManager

### Tasks

- Track player contributions.
- Calculate main pot.
- Calculate side pots.
- Return uncalled excess bets.
- Determine eligible winners.
- Evaluate each eligible player.
- Split tied pots.
- Distribute odd chips.
- Reset pot state after settlement.

### Testing

- Single winner.
- Multiple winners.
- Folded contributions.
- Multiple all-ins.
- Multiple side pots.
- Split pots.
- Odd-chip distribution.
- Chip conservation.

### Deliverables

A complete and independently testable settlement system.

### Acceptance Criteria

Total chips before settlement must equal total chips after settlement.

Every pot must be awarded only to eligible players.

---

## Phase 6: Texas Hold'em

**Objective:** Deliver the first fully playable poker variant.

**Status:** Complete, with a scope change (DECISIONS.md D-22). The playable Hold'em engine (blinds, four betting rounds, burn cards, showdown, pots) was delivered by Phases 3, 5 and 7. This phase added the missing piece, complete predefined game scenarios: `StackedRandomProvider` lets a test fix every card while the engine runs unchanged, and `PlayerRegistration::startingChips` allows unequal buy-ins. `tests/unit/engine/GameScenarioTests.cpp` plays nine hands with hand-computed payouts (flush vs pair, odd-chip split, three all-ins with side pot and returned bet, short big blind, raise/bet/fold arithmetic, all-in elimination, Omaha 2+3 versus Hold'em, two stacked hands). The extraction of an `IGameRules` abstraction and `TexasHoldemRules`/`OmahaRules` classes is moved to Phase 9: Hold'em and Omaha differ only in data (`VariantLayout`), so an interface now would be speculative; Five-Card Draw is the first variant with a different shape (draw phase, no board) and will drive the design.

### Components

- TexasHoldemRules
- Hold'em phase management
- Community card management
- Hold'em-specific configuration

### Tasks

- Implement two private cards per player.
- Implement pre-flop.
- Implement flop.
- Implement turn.
- Implement river.
- Implement burn cards.
- Integrate betting engine.
- Integrate hand evaluator.
- Integrate pot settlement.
- Implement showdown.

### Testing

Use complete predefined game scenarios.

### Deliverables

Fully playable Texas Hold'em engine.

### Acceptance Criteria

- Two to nine players supported.
- Complete hand lifecycle works.
- All betting structures configured for the variant work.
- Correct winners are identified.
- All chips are accounted for.

**Milestone:** First complete playable poker game.

---

## Phase 7: Command-Line Interface

**Objective:** Allow human players to play through the terminal.

**Status:** Complete. `poker_cli` plays hot-seat Texas Hold'em (and Omaha) for 2–9 players with all three betting structures, the pass-to-player prompt, input validation through the engine, and a game-over summary. `IGameView` and `CLIView` are folded into `CliRenderer`/`CliApplication` (see CLASS_DESIGN §10.3). The MVP definition in AGENTS.md §16 is met, apart from the still-open Phase 0 items (CI, formatting).

### Components

- IGameView
- IPlayerInput
- CLIView
- CLIInputHandler
- CLIApplication

### Tasks

- Display game information.
- Display community cards.
- Display player status.
- Display current pot.
- Display current wager.
- Show the active player's available actions.
- Accept player actions.
- Display game results.
- Support game configuration.

### Privacy Requirements

- Only the active player's private cards may be shown.
- Clear the screen and show a "pass to Player X" prompt before revealing private cards (DECISIONS.md D-10).
- Other players' private cards must remain hidden.
- Public game information must be separated from private information.

### Deliverables

Interactive local multiplayer Texas Hold'em CLI.

### Acceptance Criteria

- Multiple humans can play locally.
- Player actions are validated by the engine.
- Invalid input does not corrupt the game.
- Game results are displayed correctly.

---

## Phase 8: Omaha

**Objective:** Add Omaha using the existing engine.

**Status:** Complete. The engine runs Omaha through `CommunityCardRules::omaha()` (four private cards, exactly two used at showdown, Pot-Limit by default). Phase 8 added `OmahaScenarioTests` (hand-computed): four cards dealt and Pot-Limit default, a straight that needs only one hole card does not count (contrasted with Hold'em on the same cards), a board of quads plays only as trips, identical hands split the pot, three all-ins with main pot / side pot / returned bet, the pot-limit raise cap (D-13) and refusal of an all-in larger than the pot. Evaluator-level selection and tie-break tests exist in `ShowdownEvaluatorTests`, and Omaha sessions are included in the 300-seed engine simulation.

### Tasks

- Implement four private cards.
- Implement community cards.
- Enforce exactly two private cards.
- Enforce exactly three community cards.
- Implement Pot-Limit Omaha configuration.
- Integrate existing betting and settlement systems.

### Testing

- Omaha-specific card selection.
- Incorrect combinations.
- Tie-breakers.
- All-in scenarios.
- Side pots.
- Full game simulations.

### Deliverables

Playable Omaha, initially Pot-Limit Omaha.

### Acceptance Criteria

- Omaha restrictions are always enforced.
- Existing Texas Hold'em functionality remains unaffected.
- All Omaha tests pass.

---

## Phase 9: Five-Card Draw

**Objective:** Add draw poker.

**Status:** Complete. `rules::IGameRules` (`CommunityCardRules`, `FiveCardDrawRules`) replaced `VariantLayout` (D-22). `GameEngine::processDraw` runs the exchange; `Deck::returnToStock` implements the muck reshuffle (D-08); defaults are in D-23. The CLI gained `--variant draw`, `draw N N` and `stand`. Tests: `DrawScenarioTests` (13 hand-computed scenarios incl. 9-player stock exhaustion), `DrawSimulationTests` (300 seeded sessions), `GameRulesTests`, `Deck::returnToStock`, CLI parser/renderer/application draw tests.

### Tasks

- Implement five private cards.
- Implement initial betting.
- Implement discard selection.
- Implement replacement card distribution.
- Implement draw limits.
- Implement second betting round.
- Implement showdown.

### Testing

- No cards discarded.
- One card discarded.
- Multiple cards discarded.
- Maximum discard limit.
- Invalid discard selection.
- Replacement deck integrity.
- Stock exhaustion and muck reshuffle (DECISIONS.md D-08).
- Full game simulation.

### Deliverables

Playable Five-Card Draw.

### Acceptance Criteria

- Draw rules work correctly.
- No duplicate cards are introduced.
- Existing variants remain unaffected.

---

## Phase 10: GUI Interface

**Objective:** Introduce a graphical presentation layer.

**Status:** First version done. Technology chosen: a React web client (DECISIONS.md D-24). `interfaces/web/` holds `WebApi` (JSON adapter, per-seat tokens, no rules, 16 unit tests) and the `poker_web` server; `interfaces/gui/` holds the React app (setup, hot-seat cover screen, table, betting controls built from `legalActions`, draw selection, event log, resume after reload, optional card artwork, 10 unit tests). Verified end to end in headless Chrome (deal, raise through the UI, settle, reload, second hand, Five-Card Draw exchange). One phone per player works by polling: each seat opens a personal link (token in the URL fragment), long-polls the `since` cursor (D-25), ignores stale replies, shows the tab title "Your turn", and tolerates two players pressing deal at once; verified with three isolated browser contexts. A web app manifest and icons allow adding it to a phone's home screen (not yet tried on a real device). Open: offline support (needs HTTPS), Capacitor packaging, animations.

### Tasks

- Design table layout.
- Display player seats.
- Display community cards.
- Display chip stacks.
- Display pot and betting information.
- Display player actions.
- Handle user input.
- Implement private card visibility.
- Integrate GUI with application services.

### Architecture Requirement

The GUI must use the same application and game engine as the CLI.

It must not implement its own poker rules.

### Deliverables

Graphical local multiplayer poker interface.

### Acceptance Criteria

- All supported variants work through GUI.
- Game logic remains unchanged.
- Player privacy is maintained.
- CLI and GUI produce equivalent game outcomes for equivalent inputs.

---

## Phase 11: Advanced Features

**Status:** Started. Hand history (D-26), saving web games across restarts (D-27) computer players (D-29) with self-play learning (D-30), and user accounts with recorded results (D-31) are done; replay, CLI save, stronger or configurable strategies, statistics and the rest are open.

**Objective:** Prepare the application for future expansion.

### Potential Features

- AI-controlled players.
- Configurable player strategies.
- Game history.
- Hand replay.
- Statistics.
- Persistent player profiles.
- Configurable tournament mode.
- Game save and restore.
- Advanced game configuration.

### Acceptance Criteria

Each feature must be implemented as an independent extension without breaking existing engine behavior.

---

## Phase 12: Network Multiplayer

**Objective:** Support players connecting from different computers.

### Possible Architecture

- Authoritative game server.
- Network client.
- Game session manager.
- Player authentication.
- Message protocol.
- Connection management.
- Reconnection handling.

### Tasks

- Define network protocol.
- Implement server-side game sessions.
- Implement client connections.
- Synchronize public game state.
- Deliver private player state securely.
- Validate actions on the server.
- Handle disconnections.
- Handle reconnections.
- Add network integration tests.

### Security Requirements

- Never trust client-submitted game state.
- Validate every action on the server.
- Never broadcast private cards to unauthorized players.
- Keep random card generation server-controlled.

### Deliverables

Network-enabled multiplayer poker.

---

# 5. Phase Dependency Map

The development sequence is:

1. Project Foundation
2. Domain Layer
3. Hand Evaluation
4. Core Game Engine
5. Betting Engine
6. Pot Management
7. Texas Hold'em
8. CLI
9. Omaha
10. Five-Card Draw
11. GUI
12. Advanced Features
13. Network Multiplayer

Some phases can overlap after their dependencies are stable.

For example, CLI work can begin once the application interfaces and basic Hold'em game lifecycle are ready.

---

# 6. Milestone Summary

| Milestone | Deliverable                   |
| --------- | ----------------------------- |
| M0        | Project builds and tests      |
| M1        | Domain model completed        |
| M2        | Hand evaluator completed      |
| M3        | Core game engine completed    |
| M4        | Betting engine completed      |
| M5        | Pot management completed      |
| M6        | Texas Hold'em engine playable |
| M7        | CLI multiplayer playable      |
| M8        | Omaha playable                |
| M9        | Five-Card Draw playable       |
| M10       | GUI playable                  |
| M11       | Advanced features             |
| M12       | Network multiplayer           |

---

## 6.1 Release Scope

The first release (MVP, DECISIONS.md D-02) is M7: Texas Hold'em, No-Limit, playable in the CLI with hot-seat multiplayer. M8 (Omaha) and M9 (Five-Card Draw) complete the initial variant scope.

---

# 7. Definition of Done

Every milestone must satisfy:

- Functional requirements completed.
- Unit tests passing.
- Integration tests passing where applicable.
- Relevant documentation updated.
- No known critical defects.
- CI pipeline passing.
- Code reviewed.
- Architecture consistency verified.

A milestone must not be marked complete merely because the application compiles.

---

# 8. Risk Management

| Risk                            | Mitigation                           |
| ------------------------------- | ------------------------------------ |
| Complex betting edge cases      | Dedicated betting tests              |
| Incorrect hand evaluation       | Predefined test combinations         |
| Side-pot errors                 | Chip conservation properties         |
| Overengineered architecture     | Implement only required abstractions |
| Variant-specific rule conflicts | Isolate variant rules                |
| UI tightly coupled to engine    | Use application interfaces           |
| Random test failures            | Record and reuse random seeds        |
| Network security issues         | Authoritative server design          |
| Memory defects                  | Sanitizers and static analysis       |

---

# 9. Initial Implementation Priorities

The first development cycle should focus only on:

1. Project setup.
2. Card and deck.
3. Hand.
4. Player.
5. Hand evaluator.
6. Hand comparator.
7. Unit tests.

Do not start GUI, networking, AI, or advanced tournament features during this cycle.

The first objective is to establish a trustworthy domain model and evaluation engine.

---

# 10. Final Roadmap Principle

The project should evolve from a reliable poker engine into a complete poker platform.

The core engine must remain independent of how users interact with the game.

CLI, GUI, AI, and network multiplayer are different ways to interact with the same underlying engine.

**Build the rules once. Test them thoroughly. Reuse them everywhere.**

---

**End of DEVELOPMENT_ROADMAP.md**
