# AGENTS.md

# Modular Poker Game Engine – Development Instructions

**Project:** Modular Poker Game Engine  
**Language:** Modern C++  
**Standard:** C++20 (confirmed; see docs/DECISIONS.md D-01)  
**Build System:** CMake  
**Testing Framework:** GoogleTest  
**Document Version:** 1.0

---

# 1. Project Overview

This repository contains a modular, extensible poker game engine implemented in modern C++.

The project supports multiple poker variants through a shared game engine and variant-specific rules.

## Initial Poker Variants

1. Texas Hold'em
2. Omaha (Pot-Limit Omaha preferred)
3. Five-Card Draw

## Supported Players

- Minimum: 2
- Maximum: 9

## Planned Interfaces

- Command-Line Interface (CLI)
- Graphical User Interface (GUI)
- Future network multiplayer interface

## Project Objectives

- Learn and apply modern C++ and object-oriented programming.
- Build a production-quality modular poker engine.
- Maintain clean architecture.
- Support multiple poker variants.
- Ensure poker-rule correctness.
- Enable future AI and network multiplayer extensions.

---

# 2. Mandatory Documentation

Before implementing or modifying functionality, consult the relevant project documentation.

| Document               | Purpose                             |
| ---------------------- | ----------------------------------- |
| GAME_DESIGN.md         | Functional and product requirements |
| ARCHITECTURE.md        | System architecture                 |
| GAME_RULES.md          | Poker rules and game behavior       |
| CLASS_DESIGN.md        | Classes and responsibilities        |
| TESTING_STRATEGY.md    | Testing requirements                |
| DEVELOPMENT_ROADMAP.md | Implementation sequence             |
| DECISIONS.md           | Confirmed decisions and open items  |

## Documentation Priority

When requirements appear inconsistent:

1. Identify the conflicting requirements.
2. Check the relevant design and rules documents.
3. Prefer explicit poker rules for game behavior.
4. Prefer architecture documentation for component boundaries.
5. Do not silently introduce a new interpretation.
6. Update docs/DECISIONS.md first, then the relevant documentation, when a decision changes.
7. Documents in `docs/archive/` are historical and are not a source of truth.

If an important requirement is ambiguous, document the ambiguity and request clarification rather than inventing behavior.

---

# 3. Core Architectural Principles

All contributors and AI agents must follow these principles.

## 3.1 Separation of Responsibilities

Keep these layers separate:

- Domain
- Game Engine
- Variant Rules
- Hand Evaluation
- Application
- Presentation
- Infrastructure

A presentation component must never independently implement poker rules.

## 3.2 Composition Over Inheritance

Prefer composition when combining behavior.

Use inheritance only when there is a genuine interchangeable abstraction.

Avoid unnecessary deep class hierarchies.

## 3.3 Single Responsibility

Each class should have a clear and limited responsibility.

Examples:

- Card represents one playing card.
- Deck manages available cards.
- Hand manages a collection of cards.
- HandEvaluator evaluates poker combinations.
- BettingEngine validates and processes betting actions.
- PotManager calculates and distributes pots.
- GameEngine coordinates the game lifecycle.

Do not combine unrelated responsibilities in one class.

## 3.4 Dependency Direction

High-level components should depend on abstractions where appropriate.

Domain objects should not depend on:

- CLI
- GUI
- Networking
- Database systems
- User interface frameworks

## 3.5 Controlled State Mutation

Avoid exposing mutable internal game state publicly.

State changes must occur through validated engine operations.

Do not allow UI components to directly modify:

- Player chip balances
- Player statuses
- Betting contributions
- Pot amounts
- Game phases
- Private cards

---

# 4. Repository Structure

Follow the established directory structure.

    poker-engine/
    │
    ├── docs/
    │   ├── GAME_DESIGN.md
    │   ├── ARCHITECTURE.md
    │   ├── GAME_RULES.md
    │   ├── CLASS_DESIGN.md
    │   ├── TESTING_STRATEGY.md
    │   ├── DEVELOPMENT_ROADMAP.md
    │   ├── DECISIONS.md
    │   └── archive/
    │
    ├── include/
    │   └── poker/
    │       ├── domain/
    │       ├── engine/
    │       ├── rules/
    │       ├── evaluation/
    │       ├── application/
    │       ├── interfaces/
    │       └── common/
    │
    ├── src/
    │   ├── domain/
    │   ├── engine/
    │   ├── rules/
    │   ├── evaluation/
    │   ├── application/
    │   └── common/
    │
    ├── interfaces/
    │   ├── cli/
    │   └── gui/
    │
    ├── tests/
    │   ├── unit/
    │   ├── integration/
    │   ├── simulation/
    │   └── fixtures/
    │
    ├── CMakeLists.txt
    ├── README.md
    ├── AGENTS.md
    └── .gitignore

Do not introduce new top-level directories without a clear architectural reason.

---

# 5. C++ Coding Standards

## 5.1 Language Standard

Use modern C++.

Preferred features:

- Strongly typed enums.
- RAII.
- Smart pointers.
- Standard containers.
- Const correctness.
- Value semantics.
- Move semantics where appropriate.
- Standard algorithms.
- Structured bindings where useful.
- `std::optional` for optional values.
- `std::variant` for well-defined alternative types.

Avoid unnecessary low-level memory management.

## 5.2 Naming Conventions

Use consistent naming.

| Element     | Convention       | Example       |
| ----------- | ---------------- | ------------- |
| Classes     | PascalCase       | HandEvaluator |
| Structs     | PascalCase       | BettingResult |
| Functions   | camelCase        | evaluateHand  |
| Variables   | camelCase        | playerBalance |
| Constants   | UPPER_SNAKE_CASE | MAX_PLAYERS   |
| Enums       | PascalCase       | PlayerStatus  |
| Enum values | PascalCase       | AllIn         |
| Namespaces  | lowercase        | poker::engine |

## 5.3 Header and Source Files

Use:

- `.hpp` for headers.
- `.cpp` for implementation files.

Prefer one logical class or closely related group of types per header.

Use include guards or `#pragma once` consistently.

Do not place unrelated implementations in large source files.

## 5.4 Const Correctness

Use `const` wherever mutation is not required.

Read-only methods should be const-qualified.

Avoid mutable public member variables.

## 5.5 Memory Management

Use:

- `std::unique_ptr` for exclusive ownership.
- `std::shared_ptr` only when shared ownership is genuinely required.
- References or pointers for non-owning access, with clear lifetime guarantees.
- Value types for small domain objects when appropriate.

Avoid raw owning pointers.

Do not use manual memory allocation unless there is a demonstrated need.

## 5.6 Error Handling

Use clear and consistent error handling.

Possible approaches include:

- `std::optional` for absent values.
- A project-defined `Result<T, E>` type (`std::expected` is C++23 and is not used; see DECISIONS.md D-01).
- Explicit result types for expected business-rule failures.
- Exceptions for exceptional failures where appropriate.

Invalid player actions should normally be represented as validated action results, not unexpected application crashes.

---

# 6. Poker Domain Rules

Poker rules are business requirements, not presentation behavior.

Every implementation must follow GAME_RULES.md.

## 6.1 Card Integrity

- Standard deck contains 52 unique cards.
- No jokers in the initial implementation.
- A card cannot be dealt to multiple locations in the same hand.
- Deck operations must preserve card integrity.

## 6.2 Hand Evaluation

Implement all documented hand rankings and tie-breakers.

Important requirements:

- Ace-low straight support.
- Correct kicker comparison.
- Correct full-house comparison.
- Correct flush comparison.
- Correct five-card selection.

## 6.3 Omaha

Omaha must use exactly:

- Two private cards.
- Three community cards.

Do not implement Hold'em-style unrestricted card selection for Omaha.

## 6.4 Betting

Support:

- No-Limit
- Pot-Limit
- Fixed-Limit

All betting operations must validate:

- Available chips.
- Current wager.
- Minimum raise.
- Player status.
- Betting-round state.

## 6.5 Pot Management

The engine must correctly support:

- Main pots.
- Side pots.
- Folded contributions.
- Uncalled bet returns.
- Split pots.
- Odd-chip distribution.

Chip conservation is mandatory.

---

# 7. Testing Requirements

Tests must be developed alongside implementation.

Never postpone all testing until the end.

## 7.1 Unit Tests

Every major domain and engine component must have unit tests.

## 7.2 Integration Tests

Test interactions between:

- Deck and card dealer.
- Player and betting engine.
- Betting engine and pot manager.
- Evaluator and settlement.
- Application services and game engine.

## 7.3 Regression Tests

Every fixed defect should have a corresponding regression test.

## 7.4 Simulation Tests

Randomized games must validate:

- No duplicate cards.
- Valid game-state transitions.
- Valid player actions.
- Correct chip accounting.
- Correct pot eligibility.

Record random seeds for reproducibility.

## 7.5 Mandatory Test Execution

Before completing a task:

1. Build the affected targets.
2. Run relevant unit tests.
3. Run relevant integration tests.
4. Run regression tests.
5. Check game invariants.
6. Run the broader test suite when practical.

Never claim tests passed unless they were actually executed successfully.

---

# 8. Game Invariants

These invariants must remain true throughout implementation.

## 8.1 Card Invariants

- No duplicate card exists in the same game hand.
- Every card belongs to the configured deck.
- Card counts follow variant rules.

## 8.2 Player Invariants

- Chip balances cannot be negative.
- Folded players cannot act.
- All-in players cannot make further contributions.
- Player identifiers are unique within a game.

## 8.3 Betting Invariants

- Invalid actions do not modify game state.
- Contributions cannot exceed available chips.
- Betting rounds must eventually complete or terminate.
- Only eligible players may act.

## 8.4 Pot Invariants

- Contributions are accounted for.
- Folded players cannot win pots.
- Side-pot eligibility is respected.
- Total winnings equal the settled pot amount.

## 8.5 Game Invariants

- State transitions must be valid.
- A completed hand cannot accept more actions.
- A hand must not be settled more than once.
- Private player information must not leak through public views.

---

# 9. AI Agent Working Instructions

AI coding agents must work incrementally.

## 9.1 Before Starting a Task

1. Read AGENTS.md.
2. Read the relevant design documents.
3. Inspect existing repository structure.
4. Identify related classes.
5. Understand dependencies.
6. Identify existing tests.
7. Define the smallest appropriate implementation scope.

Do not rewrite unrelated components.

## 9.2 During Implementation

1. Follow existing conventions.
2. Preserve established architecture.
3. Keep changes focused.
4. Add tests for new behavior.
5. Avoid unnecessary dependencies.
6. Avoid duplicated business logic.
7. Update documentation when behavior changes.
8. Do not introduce speculative abstractions.

## 9.3 After Implementation

1. Build the affected targets.
2. Execute relevant tests.
3. Review compiler warnings.
4. Check for memory and state-management issues.
5. Review architectural boundaries.
6. Summarize changed files.
7. Report tests actually executed.
8. Identify remaining limitations.

## 9.4 Do Not

- Implement features outside the requested scope.
- Rewrite the entire architecture without approval.
- Bypass validation to make tests pass.
- Hardcode game outcomes.
- Use random results in deterministic unit tests.
- Duplicate poker rules in CLI or GUI.
- Expose private player cards.
- Ignore chip accounting.
- Remove tests simply because they fail.
- Introduce unnecessary frameworks.
- Claim completion without validation.

---

# 10. Feature Development Workflow

Every new feature should follow this workflow:

1. Understand the requirement.
2. Check existing documentation.
3. Identify the responsible layer.
4. Identify affected components.
5. Define expected behavior.
6. Define edge cases.
7. Design the smallest appropriate change.
8. Implement the feature.
9. Add automated tests.
10. Execute tests.
11. Update documentation.
12. Review architectural consistency.

A feature is not complete until its tests and documentation are updated.

---

# 11. Pull Request and Code Review Standards

Every pull request should include:

## Description

- What changed?
- Why was it changed?
- Which components are affected?

## Testing

- Which tests were added?
- Which tests were executed?
- Did all tests pass?

## Architecture

- Does the change follow the existing architecture?
- Does it introduce new dependencies?
- Does it affect public interfaces?

## Risk

- Could this change affect existing variants?
- Could it affect betting calculations?
- Could it affect chip accounting?
- Could it expose private information?

Changes affecting betting, hand evaluation, or pot management require particular attention.

---

# 12. Documentation Maintenance

Update documentation whenever:

- A class is introduced or removed.
- A public interface changes.
- A poker rule changes.
- A new variant is introduced.
- A new betting structure is introduced.
- Architecture boundaries change.
- New dependencies are added.
- Testing requirements change.

Do not allow documentation to describe behavior that no longer exists.

---

# 13. Performance and Optimization

Correctness comes first.

Optimize only after profiling identifies a genuine performance problem.

Potential optimization areas:

- Hand evaluation.
- Card combination generation.
- Large-scale simulations.
- Network message processing.

Do not sacrifice readability or correctness for speculative performance improvements.

---

# 14. Security and Future Network Development

When networking is introduced:

- The server must be authoritative.
- Clients must submit actions, not authoritative game state.
- Server-side validation is mandatory.
- Private card information must be protected.
- Random card generation must remain server-controlled.
- Invalid network messages must be rejected.
- Disconnection and reconnection must be handled safely.

Network features must not weaken the integrity of the core game engine.

---

# 15. Current Development Scope

Until the core engine is stable, prioritize:

1. Domain model.
2. Deck and card management.
3. Hand evaluator.
4. Core game lifecycle.
5. Betting engine.
6. Pot management.
7. Texas Hold'em.
8. CLI multiplayer.
9. Omaha.
10. Five-Card Draw.

Do not prioritize:

- Online multiplayer.
- AI opponents.
- Tournament management.
- Persistent player profiles.
- Advanced statistics.
- Complex GUI animations.

These are future extensions.

---

# 16. Completion Definition

## First release (MVP, DECISIONS.md D-02)

The first release is ready when:

- Texas Hold'em (No-Limit) works end to end.
- CLI hot-seat multiplayer works, with the pass-to-player privacy prompt.
- Betting rules are validated.
- Side pots are handled correctly.
- Chip conservation is maintained.
- Automated tests pass.
- Documentation is current.
- No known critical defects remain.

## Full initial scope

The initial scope is complete when, in addition:

- Omaha works end to end.
- Five-Card Draw works end to end.

GUI and network multiplayer may be released in later milestones.

---

# 17. Final Instruction to AI Agents

You are contributing to a modular poker engine, not writing a one-off poker program.

Your responsibility is to maintain:

- Correct poker behavior.
- Clean C++ design.
- Modular architecture.
- Testability.
- Extensibility.
- Documentation quality.

Always understand the existing design before implementing new functionality.

When uncertain, inspect the relevant documentation and repository code. Do not invent rules or silently change architecture.

**Implement small, test thoroughly, preserve invariants, and keep the engine independent of its interfaces.**

---

**End of AGENTS.md**
