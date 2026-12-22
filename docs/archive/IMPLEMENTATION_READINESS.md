> **ARCHIVED – historical document.** Superseded by `docs/DECISIONS.md` and the updated canonical documents. Do not use as a source of truth.

# IMPLEMENTATION_READINESS.md

# Poker Game Engine — Implementation Readiness Audit

**Document type:** Engineering readiness assessment
**Status:** Pre-implementation
**Current stage:** Documentation and specification
**Next stage:** C++ project foundation

---

## 1. Purpose

This document defines the readiness criteria for starting implementation of the Poker Game Engine.

The goal is to prevent premature coding, inconsistent architecture, and expensive redesign later.

Before implementation begins, the project must have:

- Consistent documentation.
- Clear component responsibilities.
- Defined game rules.
- A practical MVP scope.
- A testing strategy.
- A build-system plan.
- Explicitly recorded unresolved decisions.

This is an engineering gate, not a requirement to finalize every possible future feature.

---

## 2. Documentation Inventory

The following documents form the initial specification set.

| Document                    | Responsibility                       | Required status  |
| --------------------------- | ------------------------------------ | ---------------- |
| README.md                   | Project introduction and navigation  | Review           |
| GAME_DESIGN.md              | Product requirements and game design | Review           |
| ARCHITECTURE.md             | System architecture                  | Review           |
| GAME_RULES.md               | Poker rules                          | Review           |
| CLASS_DESIGN.md             | Class responsibilities               | Review           |
| TESTING_STRATEGY.md         | Testing approach                     | Review           |
| DEVELOPMENT_ROADMAP.md      | Development sequence                 | Review           |
| AGENTS.md                   | Development-agent instructions       | Review           |
| SPECIFICATION_REVIEW\.md    | Cross-document consistency           | Review           |
| IMPLEMENTATION_READINESS.md | Implementation entry criteria        | Current document |

### Documentation acceptance criteria

- Every document has a clear purpose.
- No document contradicts the canonical architecture.
- Poker rules are consistent across documents.
- Class responsibilities are not duplicated.
- The MVP is clearly identified.
- Future features are separated from initial requirements.
- All internal Markdown links resolve correctly.
- Proposed decisions are not presented as confirmed facts.

---

## 3. Architecture Readiness

### 3.1 Required architecture decisions

| Component      | Required responsibility                 | Readiness |
| -------------- | --------------------------------------- | --------- |
| Card           | Represents a playing card               | Defined   |
| Deck           | Manages the card collection and shuffle | Defined   |
| Hand           | Represents a collection of cards        | Defined   |
| Player         | Represents a participant                | Defined   |
| GameState      | Holds current game state                | Defined   |
| GameEngine     | Coordinates game execution              | Defined   |
| GameController | Handles application-level requests      | Defined   |
| BettingEngine  | Validates and processes betting         | Defined   |
| PotManager     | Calculates and manages pots             | Defined   |
| HandEvaluator  | Evaluates five-card combinations        | Defined   |
| Variant Rules  | Defines variant-specific behavior       | Defined   |
| DealerManager  | Manages button and positions            | Defined   |
| CardDealer     | Handles card distribution               | Defined   |

### 3.2 Architecture acceptance criteria

- [x] Every component has one primary responsibility.
- [x] Core domain classes do not depend on the CLI.
- [x] Core domain classes do not depend on the GUI.
- [x] Variant rules do not duplicate the entire game engine.
- [x] GameState mutation is controlled.
- [x] Betting and pot calculations are separate responsibilities.
- [x] Randomness can be injected.
- [x] Application services can support different interfaces.
- [x] Ownership and object lifetimes are documented.
- [x] Error handling is consistent.

### 3.3 Design principle

Prefer composition over inheritance.

Use interfaces and polymorphism where behavior genuinely needs to be interchangeable.

Avoid creating abstractions simply to demonstrate a design pattern.

---

## 4. Poker Rules Readiness

### 4.1 Core rules

| Rule                 | Current specification | Remaining work                            |
| -------------------- | --------------------- | ----------------------------------------- |
| Deck                 | Standard 52 cards     | None                                      |
| Jokers               | Excluded              | None                                      |
| Players              | 2–9                   | Define minimum viable table configuration |
| Hand rankings        | Standard rankings     | Confirm royal-flush representation        |
| Ace-low straight     | Supported             | Add edge-case tests                       |
| Suit tie-break       | Not permitted         | None                                      |
| Main pot             | Supported             | Add tests                                 |
| Side pots            | Supported             | Add tests                                 |
| Tied pots            | Equal distribution    | Define odd-chip handling                  |
| Folded contributions | Remain in pots        | Add tests                                 |

### 4.2 Variant rules

| Variant        | Initial configuration | Remaining work                      |
| -------------- | --------------------- | ----------------------------------- |
| Texas Hold'em  | No-Limit              | Confirm blind and betting details   |
| Omaha          | Pot-Limit Omaha       | Confirm exact variant configuration |
| Five-Card Draw | Fixed-Limit           | Confirm draw and betting details    |

### 4.3 Betting-rule decisions

The following require explicit confirmation or a documented rule model:

- Minimum raise calculation.
- Short all-in behavior.
- Cumulative short-raise reopening.
- Fixed-limit raise cap.
- Pot-limit maximum raise calculation.
- Heads-up blind and action order.
- Odd-chip distribution.
- Uncalled excess handling.

Do not begin the complete betting implementation until these rules have unambiguous acceptance tests.

---

## 5. Recommended MVP

The initial MVP should be intentionally smaller than the full project vision.

### MVP 1 — Core Texas Hold'em

The first playable milestone should include:

- Standard 52-card deck.
- Two to nine human players.
- Player chip stacks.
- Dealer button.
- Small and big blinds.
- Two private cards per player.
- Community-card dealing.
- Pre-flop, flop, turn, and river.
- No-Limit betting.
- Fold, check, call, bet, raise, and all-in.
- Hand evaluation.
- Main pot and side pots.
- Showdown.
- Chip settlement.
- Command-line interaction.
- Automated tests.

### MVP exclusions

Do not include these in the first playable milestone:

- Network multiplayer.
- GUI.
- AI opponents.
- Tournament management.
- Player accounts.
- Persistent statistics.
- Real-money functionality.
- Advanced animations.
- Additional poker variants.

These can be introduced after the core engine is validated.

---

## 6. Testing Readiness

Testing must be designed alongside implementation.

### 6.1 Unit testing

Required areas:

- Card creation and validation.
- Deck initialization.
- Shuffle behavior.
- Card uniqueness.
- Hand evaluation.
- Hand comparison.
- Player chip management.
- Betting validation.
- Pot calculation.
- Side-pot creation.
- Settlement.

### 6.2 Integration testing

Required scenarios:

- Complete Hold'em hand.
- Player folds.
- All players but one fold.
- All-in with one opponent.
- Multiple all-in players.
- Side-pot settlement.
- Tied showdown.
- Invalid player action.
- Insufficient chips.
- Invalid game configuration.

### 6.3 Property-based testing

Important invariants:

1. A standard deck contains exactly 52 unique cards.
2. No card is dealt twice during a hand.
3. A player's chip balance cannot become negative.
4. Total chips are conserved through settlement.
5. A folded player cannot win a pot.
6. A player cannot act out of turn.
7. Invalid actions do not mutate game state.
8. An Omaha hand uses exactly two private and three community cards.
9. Reproducible seeds produce reproducible test scenarios when the same random implementation and environment are used.

### 6.4 Testing acceptance criteria

- [x] GoogleTest integrated.
- [x] CTest integrated.
- [x] Unit tests organized by component.
- [x] Integration tests organized by scenario.
- [x] Deterministic test card sequences supported.
- [x] Sanitizers available in development builds.
- [x] CI executes the test suite.

---

## 7. Build-System Readiness

### 7.1 Initial environment

Recommended baseline:

- C++20.
- CMake.
- GoogleTest.
- Git.
- A compatible C++ compiler.

### 7.2 CMake responsibilities

The build system should support:

- Core library.
- CLI executable.
- Test executable.
- Optional GUI target in a later phase.
- Debug and release configurations.
- Sanitizer options.
- Dependency management.

### 7.3 Initial targets

Proposed target structure:

| Target        | Purpose                        |
| ------------- | ------------------------------ |
| `poker_core`  | Core engine and domain library |
| `poker_cli`   | Command-line application       |
| `poker_tests` | Automated tests                |

The GUI target should be introduced only when its framework and architecture are selected.

### 7.4 Build acceptance criteria

- [x] Clean CMake configuration.
- [x] Core library builds independently.
- [x] CLI links against core library.
- [x] Tests link against core library.
- [x] No interface-specific dependency in the core library.
- [x] Debug build works.
- [x] Release build works.
- [x] Test command is documented.

---

## 8. Code Quality Standards

The implementation should follow these standards.

### C++ practices

- Prefer RAII.
- Prefer value types where appropriate.
- Use `const` correctly.
- Avoid unnecessary raw owning pointers.
- Avoid global mutable state.
- Use scoped enumerations.
- Keep functions focused.
- Keep interfaces small.
- Use standard-library facilities appropriately.
- Document non-obvious rules and invariants.

### Error handling

The project should define a consistent strategy for:

- Invalid actions.
- Invalid game configuration.
- Insufficient chips.
- Invalid cards.
- Invalid game-state transitions.
- Empty or exhausted deck.
- Impossible settlement states.

Invalid actions should not partially mutate game state.

### Static analysis

Introduce compiler warnings and static analysis incrementally.

Recommended tools:

- Compiler warning flags.
- AddressSanitizer.
- UndefinedBehaviorSanitizer.
- Clang-Tidy.

---

## 9. Security and Fairness Readiness

Although the initial project is local and educational, the design should avoid unsafe assumptions.

### Initial requirements

- Private cards must not be exposed to unauthorized players.
- Player actions must be validated by the engine.
- Game-state transitions must be controlled.
- Randomness must be injectable.
- Test seeds must be reproducible.
- Game logic must not trust presentation-layer input.

### Future network requirements

Before network multiplayer:

- Server-authoritative game state.
- Authentication and authorization.
- Secure communication.
- Protection against action replay.
- Validation of player identity and turn ownership.
- Protection of private card information.
- Reconnection and session recovery.
- Appropriate secure randomness.

Network multiplayer is a separate engineering milestone.

---

## 10. Unresolved Decisions Register

These decisions do not all block the initial project foundation. Some block only the corresponding game feature.

| ID   | Decision                   | Proposed baseline              | Blocking milestone  |
| ---- | -------------------------- | ------------------------------ | ------------------- |
| R-01 | C++ standard               | C++20                          | Project foundation  |
| R-02 | Royal flush representation | Straight-flush subtype         | Hand evaluation     |
| R-03 | Short all-in reopening     | Explicit cumulative rule model | Betting engine      |
| R-04 | Fixed-limit raise cap      | Configurable                   | Five-Card Draw      |
| R-05 | Draw replacement limit     | Three by default               | Five-Card Draw      |
| R-06 | Odd-chip distribution      | Clockwise from dealer button   | Settlement          |
| R-07 | GUI framework              | Select later                   | GUI                 |
| R-08 | Network protocol           | Select later                   | Network multiplayer |
| R-09 | Secure online randomness   | Separate design                | Network multiplayer |

A decision should be recorded in the canonical document before implementation of the affected feature.

---

## 11. Implementation Entry Gate

### Gate A — Documentation

- [x] Documentation files consolidated.
- [x] README links verified.
- [x] Architecture responsibilities reviewed.
- [x] MVP approved.
- [x] Open poker rules recorded.

### Gate B — Foundation

- [x] C++ standard selected.
- [x] Repository structure established.
- [x] CMake project created.
- [x] Compiler warnings configured.
- [x] GoogleTest integrated.
- [x] CI pipeline configured.

### Gate C — Domain and evaluation

- [x] Domain model finalized.
- [x] Card representation finalized.
- [x] Deck behavior finalized.
- [x] Hand evaluation contract finalized.
- [x] Evaluation test cases documented.

### Gate D — Game engine

- [x] GameState ownership defined.
- [x] Turn management defined.
- [x] Betting rules finalized.
- [x] Pot settlement rules finalized.
- [x] Integration scenarios documented.

### Gate E — First playable release

- [x] Texas Hold'em playable in CLI.
- [x] Betting actions validated.
- [x] Showdown works.
- [x] Pot settlement works.
- [x] Tests pass.
- [x] No known chip-conservation failures.

---

## 12. Recommended First Implementation Sequence

Once the project passes the foundation gate, implementation should proceed in this order:

1. Create the CMake project.
2. Establish the core library target.
3. Add the test target.
4. Implement the Card domain model.
5. Implement Deck.
6. Implement deterministic card-provider support for tests.
7. Implement Hand and Player.
8. Implement five-card hand evaluation.
9. Implement hand comparison and best-hand selection.
10. Implement GameState.
11. Implement turn management.
12. Implement BettingEngine.
13. Implement PotManager.
14. Implement Texas Hold'em rules.
15. Implement the first CLI.
16. Complete full-hand integration tests.

Each milestone should have tests before proceeding to the next dependent milestone.

---

## 13. Definition of Done

The first playable release is complete when:

- A complete Texas Hold'em hand can be played locally.
- Two to nine players can participate, subject to the configured table rules.
- Legal and illegal actions are correctly handled.
- Hand rankings and tie-breaks are correct.
- All-in and side-pot scenarios work.
- Tied pots are distributed correctly.
- Chip conservation is maintained.
- The CLI is independent of the core engine.
- Automated tests pass.
- The project can be built from a clean checkout using documented commands.

---

## 14. Final Assessment

The project has a substantial documentation foundation.

The remaining work is not to add more architecture for its own sake. It is to verify the existing specifications, finalize the rules that affect the first implementation, and establish the build and testing environment.

The recommended engineering sequence is:

**Documentation → Foundation → Domain → Evaluation → Betting → Settlement → Texas Hold'em → CLI → Additional Variants → GUI → Networking**

The project should not move into full poker implementation until the relevant rule decisions and test expectations are clear.

**Next milestone: Create the initial C++20/CMake repository foundation, with a compiling core library and test target, but no poker game logic yet.**
