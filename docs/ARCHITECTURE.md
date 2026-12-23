# ARCHITECTURE.md
# Modular Poker Game Engine – C++

**Document Version:** 1.0  
**Status:** Architecture Specification  
**Based on:** GAME_DESIGN.md  
**Language:** C++20  
**Architecture Style:** Layered, Modular, Object-Oriented Architecture

---

## 1. Architectural Overview

### 1.1 Objective

Define a modular architecture for a multi-variant poker game engine.

The architecture must support:

- Multiple poker variants.
- 2–9 players.
- Human and future AI players.
- CLI and GUI interfaces.
- Local and future network multiplayer.
- Reusable card and betting systems.
- Independent testing of individual components.

### 1.2 Architectural Principles

The architecture must follow:

1. Single Responsibility Principle.
2. Open/Closed Principle.
3. Dependency Inversion Principle.
4. Interface Segregation Principle.
5. Composition over inheritance.
6. Encapsulation.
7. Low coupling.
8. High cohesion.
9. Separation of business logic and presentation.

### 1.3 High-Level Architecture

The application consists of five primary layers.

**Presentation Layer**
- CLI.
- GUI.
- User input.
- Game output.

**Application Layer**
- Game service (application controller; the former GameController role).
- Session management.
- Player action submission, identity and turn-ownership checks.
- Player-specific views.

**Game Engine Layer**
- Game engine.
- Betting engine.
- Pot manager.
- Turn manager.
- Dealer manager and card dealer.

**Domain Layer**
- Card.
- Deck.
- Player.
- Hand.
- Pot.
- Game state.
- Hand ranking.

**Variant Rules Layer**
- Texas Hold'em.
- Omaha.
- Five-Card Draw.

The domain and game engine must not depend on CLI or GUI implementations.

---

## 2. Proposed Directory Structure

The project should use the following modular structure:

    poker-game/
    │
    ├── docs/
    │   ├── GAME_DESIGN.md
    │   ├── ARCHITECTURE.md
    │   ├── GAME_RULES.md
    │   ├── CLASS_DESIGN.md
    │   ├── DEVELOPMENT_ROADMAP.md
    │   ├── TESTING_STRATEGY.md
    │   └── DECISIONS.md
    │
    ├── include/
    │   └── poker/
    │       ├── domain/
    │       │   ├── Card
    │       │   ├── Deck
    │       │   ├── Hand
    │       │   ├── Player
    │       │   ├── Pot
    │       │   ├── GameState
    │       │   └── HandRank
    │       │
    │       ├── engine/
    │       │   ├── GameEngine
    │       │   ├── TurnManager
    │       │   ├── BettingEngine
    │       │   ├── PotManager
    │       │   ├── DealerManager
    │       │   └── CardDealer
    │       │
    │       ├── rules/
    │       │   ├── IGameRules
    │       │   ├── TexasHoldemRules
    │       │   ├── OmahaRules
    │       │   └── FiveCardDrawRules
    │       │
    │       ├── evaluation/
    │       │   ├── HandEvaluator
    │       │   └── HandComparator
    │       │
    │       ├── application/
    │       │   ├── GameService
    │       │   ├── GameSession
    │       │   └── PlayerActionService
    │       │
    │       ├── interfaces/
    │       │   ├── IPlayerInput
    │       │   └── IGameView
    │       │
    │       └── common/
    │           ├── Types
    │           ├── Result
    │           ├── IRandomProvider
    │           └── Exceptions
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

Note: Header and source file extensions will be `.hpp` and `.cpp` respectively. The directory structure is a logical organization, not a requirement to create every file immediately.

---

## 3. Domain Model

The domain layer contains the fundamental entities of poker.

It should not know whether the application is running in a terminal, desktop window, or network environment.

### 3.1 Card

**Responsibility:** Represent one playing card.

Attributes:
- Suit.
- Rank.

Requirements:
- Immutable after construction.
- Valid suit and rank.
- Equality comparison.
- Readable representation.

### 3.2 Deck

**Responsibility:** Manage the standard playing-card deck.

Operations:
- Initialize.
- Shuffle.
- Draw.
- Reset.
- Check remaining cards.

Dependencies:
- Card.
- Random provider (passed to `shuffle`, not stored).

A deck must not know about players or betting.

### 3.3 Hand

**Responsibility:** Represent a collection of cards.

Different contexts include:
- Player's private hand.
- Community cards.
- Evaluated five-card combination.

Requirements:
- Manage card collections.
- Support card addition and removal where permitted.
- Prevent invalid combinations.
- Provide read-only access to cards where appropriate.

### 3.4 Player

**Responsibility:** Represent a participant in the game.

Attributes:
- Player ID.
- Name.
- Player type.
- Chip balance.
- Current bet.
- Total contribution.
- Hand.
- Player status.

The Player entity must not implement the complete betting workflow.

Betting validation belongs to the BettingEngine.

### 3.5 Pot

**Responsibility:** Represent accumulated contributions.

Attributes:
- Pot amount.
- Eligible players.
- Contribution boundaries.

The Pot entity must not independently determine the winner.

Winner determination belongs to the evaluation and settlement process.

### 3.6 GameState

**Responsibility:** Represent the current state of a game.

Information:
- Selected variant.
- Current phase.
- Current player.
- Community cards.
- Players.
- Pots.
- Betting information.
- Hand number.

Private player information must be separated from public game information.

---

## 4. Poker Variant Architecture

### 4.1 Strategy Pattern

The project should use the Strategy Pattern to support multiple poker variants.

Each poker variant provides its own rule implementation.

The shared game engine interacts with a common game-rules contract rather than depending on individual variant implementations.

### 4.2 Common Rules Contract

The conceptual interface is named:

`IGameRules`

Responsibilities:

- Define variant configuration.
- Define the initial deal.
- Define the game phases.
- Define community-card distribution.
- Define player card requirements.
- Define betting-round structure.
- Define hand-evaluation selection rules.
- Define showdown requirements.

### 4.3 Variant Implementations

**TexasHoldemRules**
- Two private cards.
- Five community cards.
- Four betting rounds.
- Best five out of seven cards.

**OmahaRules**
- Four private cards.
- Five community cards.
- Four betting rounds.
- Exactly two private and three community cards.

**FiveCardDrawRules**
- Five private cards.
- Configurable draw limits.
- Discard and replacement phase.
- Variant-specific betting sequence.

### 4.4 Extensibility

Adding a new variant should require:

1. Implementing its rules contract.
2. Defining its game phases.
3. Defining its card-distribution requirements.
4. Defining its evaluation-selection rules.
5. Registering the new variant.

Existing card, player, deck, and presentation components should not require redesign.

---

## 5. Game Engine Components

### 5.1 GameEngine

The central coordination component.

Responsibilities:
- Initialize a game.
- Start a hand.
- Coordinate game phases.
- Process game progression.
- Request player actions.
- Coordinate settlement.
- Start subsequent hands.

It should coordinate specialized components rather than implement their detailed algorithms.

### 5.2 GameController (retired)

The former `GameController` is retired (DECISIONS.md D-15). Turn dispatch is handled by GameEngine together with TurnManager. Application-level request handling is the responsibility of `GameService` (section 9).

### 5.3 TurnManager

Responsibilities:
- Determine the next eligible player.
- Track current turn.
- Skip folded players.
- Skip all-in players when they cannot act.
- Detect completed betting rounds.

### 5.4 BettingEngine

Responsibilities:
- Validate betting actions.
- Process bets.
- Process calls.
- Process raises.
- Process folds.
- Process all-in actions.
- Track round contributions.
- Determine betting-round completion.

The BettingEngine must not display betting prompts.

### 5.5 PotManager

Responsibilities:
- Collect contributions.
- Calculate main pot.
- Calculate side pots.
- Determine pot eligibility.
- Distribute winnings.
- Handle split pots.
- Preserve chip accounting.

### 5.6 Phase Transitions

Game phases are an enum. The valid transitions for a variant are a transition table supplied by the variant rules and enforced by GameEngine. There is no separate GameStateManager (DECISIONS.md D-15).

---

## 6. Hand Evaluation Architecture

### 6.1 HandEvaluator

Responsible for identifying the strongest legal poker hand.

It should not manage players, betting, or game state.

### 6.2 HandComparator

Responsible for comparing evaluated hands.

It must support:
- Category comparison.
- Primary rank comparison.
- Secondary rank comparison.
- Kicker comparison.
- Tie detection.

### 6.3 Evaluation Result

The evaluation result should contain:

- Hand category.
- Relevant combination ranks.
- Kicker ranks.
- Selected five cards.
- Comparable strength information.

The comparison mechanism must not rely on card suits to break standard poker ties.

### 6.4 Variant Integration

The variant rules determine which cards are legally available for evaluation.

The evaluator determines the best legal five-card combination.

This separation prevents Omaha's card-selection rules from being incorrectly applied to Texas Hold'em.

---

## 7. Design Patterns

The following design patterns are recommended.

| Pattern | Application | Purpose |
|---|---|---|
| Strategy | Poker variants | Different poker rules |
| Enum + transition table | Game lifecycle | Manage game phases (no State classes) |
| Factory | Variant creation | Create selected variant |
| Returned events | Game events | Engine returns events from each operation; no subscriptions |
| Dependency Injection | Engine components | Reduce coupling |
| Adapter | CLI and GUI | Standardize interface interaction |
| Value type (`std::variant`) | Player actions | Represent and process actions (no command classes) |

### 7.1 Strategy Pattern

Used for variant-specific rules.

Benefits:
- Add variants independently.
- Avoid large conditional blocks.
- Keep rule implementations isolated.

### 7.2 Phase Enum and Transition Table

The lifecycle is an enum of phases plus a transition table per variant.

Each phase has clearly defined responsibilities and valid transitions.

The game must not jump to an invalid phase.

### 7.3 Factory Pattern

Used to create poker variant implementations.

The application should request a variant without directly constructing its internal rule implementation.

### 7.4 Returned Events

Every engine operation returns the list of events it produced (DECISIONS.md D-15).

Examples:
- Game started.
- Player action completed.
- Cards revealed.
- Betting round completed.
- Hand evaluated.
- Winner declared.

CLI and GUI render these events without controlling game rules. There are no subscriptions or callbacks, which keeps tests simple and suits a future network layer.

### 7.5 Player Actions as Values

Player actions are plain value types, a `std::variant` or struct of the alternatives:
- Fold.
- Check.
- Call.
- Bet.
- Raise.
- AllIn.

There is no command class hierarchy. The engine validates and executes the action value.

---

## 8. Dependency Injection and Ownership

### 8.1 Dependency Injection

Components should receive their dependencies rather than constructing tightly coupled dependencies internally.

Examples:
- GameEngine receives the selected game rules.
- Deck receives a randomization dependency.
- Application service receives the game engine.
- Presentation components receive application-facing interfaces.

### 8.2 Memory Management

Use modern C++ resource-management practices.

Preferred approaches:
- Automatic object lifetime.
- Value semantics for small domain objects.
- `std::unique_ptr` for exclusive ownership.
- `std::shared_ptr` only when shared lifetime is genuinely necessary.
- References for non-owning dependencies with guaranteed lifetime.
- `std::weak_ptr` where shared ownership relationships require non-owning references.

Avoid unnecessary raw owning pointers and manual memory management.

### 8.3 Ownership Rules

- GameSession owns its game instance.
- GameEngine owns or manages its specialized engine components.
- Player collections should have clear ownership.
- Card values should be safely copied or referenced.
- Interfaces should not own the underlying game session.

Ownership must be explicit and documented.

---

## 9. Application and Presentation Separation

### 9.1 Application Layer

The application layer acts as the boundary between presentation and game engine.

Responsibilities:
- Create sessions.
- Configure variants.
- Register players.
- Submit player actions.
- Retrieve permitted game information.
- Coordinate application workflows.

### 9.2 Presentation Interfaces

The application must expose presentation-independent operations.

The CLI and GUI should interact through the same application-facing contracts.

### 9.3 CLI

Responsibilities:
- Read user commands.
- Display cards.
- Display player information.
- Display legal actions.
- Display game events.

### 9.4 GUI

Responsibilities:
- Render the poker table.
- Render cards.
- Display player positions.
- Display betting controls.
- Present game events.

In the first GUI version (DECISIONS.md D-24) the GUI is a React single-page app in `interfaces/gui/`. It never links the engine; it talks JSON to `interfaces/web/`, a C++ adapter (`WebApi`) plus an HTTP server (`poker_web`) that owns the `GameEngine`. `WebApi` maps requests to `startHand`, `processAction` and `processDraw`, and maps engine views and events to JSON. Each seat has a token, and a request is answered with only that seat's private cards, so the same API serves a shared device now and one phone per player later. The client renders `legalActions` and never decides what is legal. A player on their own device learns of changes by long polling (D-25). The client also ships a web app manifest and icons so a phone can add it to the home screen; there is no service worker or offline mode. With `--save-dir`, `GameJournal` records each game so `WebApi` can replay it after a restart (D-27). With `--db`, `WebApi` asks `IAccounts` (`AccountService` over an `IUserStore`, implemented by `PostgresUserStore`) who is logged in, and records finished hands for linked seats (D-31). These are built only when libpq and libsodium are present.

Neither presentation implementation may directly modify internal game state.

---

## 10. Public and Private Game State

The architecture must distinguish between internal game state and player-visible information.

### 10.1 Internal Game State

Contains all information required by the engine, including every player's private cards.

### 10.2 Public Game State

Contains information that can be displayed to all participants.

### 10.3 Player-Specific Game View

Contains:
- Public game information.
- The requesting player's private cards.
- The requesting player's legal actions.

The application must construct a player-specific view rather than exposing the complete internal state.

This is particularly important for future online multiplayer.

---

## 11. Game Event Architecture

The game engine should produce meaningful events.

Implemented events (`include/poker/engine/GameEvent.hpp`):

| Event | Description |
|---|---|
| HandStarted | New hand started, with dealer and blind seats |
| PrivateCardsDealt | A player's hole cards (addressed to that player only) |
| ForcedBetPosted | An ante or blind was posted, with the amount actually posted |
| PhaseChanged | The hand moved between phases |
| CommunityCardsRevealed | New community cards exposed |
| PlayerToAct | It is a player's turn |
| PlayerActed | A validated action (fold, check, call, bet, raise, all-in) with the chips committed |
| ShowdownStarted | Remaining hands revealed, with hand names |
| HandEndedWithoutShowdown | Everyone else folded |
| UncalledBetReturned | An unmatched bet went back to its owner |
| PotAwarded | A pot (main or side) was awarded to a player |
| PlayerEliminated | A player ran out of chips |
| HandCompleted | Hand finished |

Not yet implemented (planned with the application layer): `GameCreated`, `PlayerJoined`, `BettingRoundCompleted`.

Events should be useful for:
- CLI output.
- GUI updates.
- Logging.
- Game history.
- Future network synchronization.

Private card events must only be delivered to authorized recipients. Each event carries a visibility (public, or addressed to one player), so private cards never appear in public events.

---

## 12. Testing Architecture

Every major component should have an independent test suite.

### Domain Tests
- Card.
- Deck.
- Hand.
- Player.
- Pot.

### Engine Tests
- GameEngine.
- TurnManager.
- BettingEngine.
- PotManager.
- DealerManager.

### Variant Tests
- Texas Hold'em.
- Omaha.
- Five-Card Draw.

### Application Tests
- Game creation.
- Player registration.
- Action processing.
- Player-specific state access.

### Presentation Tests
- CLI input handling.
- CLI formatting.
- GUI interaction adapters.

Core game-engine tests must run without opening a GUI or requiring network connectivity.

---

## 13. Architecture Constraints

1. The domain layer must not depend on presentation.
2. The game engine must not depend on CLI or GUI.
3. Variant-specific rules must be isolated.
4. Hand evaluation must remain independently testable.
5. Betting and pot management must remain separate.
6. Game state must only change through validated operations.
7. Application services must not duplicate poker rules.
8. Presentation must not access unauthorized private cards.
9. Shared ownership must be minimized.
10. All game-state changes must preserve valid invariants.
11. New poker variants must be addable without rewriting the core engine.
12. Interfaces must remain independent of GUI framework choices.

---

## 14. Architectural Evolution

The architecture should evolve through the following milestones.

### Initial Architecture
- Domain model.
- Shared game engine.
- Strategy-based poker variants.
- CLI interface.
- Unit testing.

### Intermediate Architecture
- Event-driven presentation.
- Improved state management.
- GUI integration.
- Automated game simulations.

### Advanced Architecture
- Network multiplayer.
- Server-authoritative sessions.
- AI player implementations.
- Persistent game history.
- Tournament support.

---

## 15. Architecture Acceptance Criteria

The architecture is approved when:

1. Each major component has a defined responsibility.
2. Each layer has clear dependency boundaries.
3. Poker variants use a shared rules contract.
4. Betting and hand evaluation are independent.
5. CLI and GUI can share the same engine.
6. Private player information is protected.
7. Memory ownership is documented.
8. Design patterns have justified use cases.
9. The architecture supports independent testing.
10. New poker variants can be added without restructuring the entire project.

---

## 16. Final Architectural Decision

The application will use a layered, modular architecture with:

- Object-oriented domain entities.
- Strategy-based poker variants.
- Phase enum with an explicit transition table.
- Factory-based variant creation.
- Engine-returned events for presentation updates.
- Value-type player actions (`PlayerAction`).
- Dependency injection.
- Explicit ownership and modern C++ memory management.

**The game engine must remain independent of its interfaces.**

The same poker engine should power the CLI, GUI, automated simulations, and future network multiplayer implementation.

---

**End of ARCHITECTURE.md**