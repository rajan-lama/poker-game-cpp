# GAME_DESIGN.md
# Modular Poker Game Engine – C++

**Document Version:** 1.0  
**Status:** Initial Specification  
**Language:** C++20  
**Project Type:** Multi-variant Poker Game Engine  
**Primary Objective:** C++ learning, software architecture experimentation, and extensible game development.

---

## 1. Project Overview

### 1.1 Introduction

The objective of this project is to develop a modular poker game engine using C++.

The system will support multiple poker variants, multiple human players, different betting mechanisms, and multiple user interfaces.

The project is intended to demonstrate practical applications of:

- Object-Oriented Programming (OOP).
- Data structures and algorithms.
- Software design patterns.
- State management.
- Game logic and rule evaluation.
- Memory management.
- Modular software architecture.
- Unit testing and integration testing.
- C++ standard libraries and modern programming practices.

The application should initially operate through a Command-Line Interface (CLI), with the architecture allowing a Graphical User Interface (GUI) to be introduced without rewriting the underlying game engine.

### 1.2 Primary Goals

1. Develop a reusable poker engine.
2. Support multiple poker variants.
3. Support 2–9 players.
4. Implement accurate card distribution and poker hand evaluation.
5. Implement betting, chips, pots, and winner determination.
6. Support human multiplayer gameplay.
7. Provide CLI and future GUI interfaces.
8. Maintain separation between game rules, game state, and presentation.
9. Build comprehensive automated tests.
10. Allow future extensions such as AI opponents and online multiplayer.

### 1.3 Design Philosophy

The application should follow these principles:

- Separation of concerns.
- Single responsibility for individual components.
- High cohesion and low coupling.
- Reusable domain models.
- Explicit game-state transitions.
- Deterministic testing wherever possible.
- Extensibility without modifying unrelated components.
- Modern C++ practices.
- No UI-dependent game logic.

---

## 2. Supported Poker Variants

The engine should support multiple poker variants through a common game framework.

### 2.1 Initial Variants

#### A. Texas Hold'em

**Rules:**

- Each player receives two private cards.
- Five community cards are revealed.
- Players construct the best five-card poker hand from their available seven cards.
- The game consists of four betting rounds.

**Game phases:**

1. Pre-flop.
2. Flop.
3. Turn.
4. River.
5. Showdown.

**Community card distribution:**

| Phase | Cards revealed |
|---|---:|
| Pre-flop | 0 |
| Flop | 3 |
| Turn | 1 |
| River | 1 |
| Total | 5 |

#### B. Omaha Poker

**Rules:**

- Each player receives four private cards.
- Five community cards are revealed.
- Players must use exactly two private cards and exactly three community cards.
- The best five-card combination determines the winner.

**Game phases:**

1. Pre-flop.
2. Flop.
3. Turn.
4. River.
5. Showdown.

The initial implementation should support Pot-Limit Omaha (PLO) as the preferred betting configuration.

#### C. Five-Card Draw

**Rules:**

- Each player receives five private cards.
- Players evaluate their initial hands.
- Players can discard and replace cards according to the configured draw limit.
- A final betting round takes place.
- Remaining players reveal their hands.

**Game phases:**

1. Initial deal.
2. First betting round.
3. Draw/discard.
4. Second betting round.
5. Showdown.

The initial configuration should allow a maximum of three card replacements per player, with a configurable alternative for other draw rules.

### 2.2 Future Variants

The architecture should allow future implementation of:

- Seven-Card Stud.
- Razz.
- Short Deck Hold'em.
- Pineapple Poker.
- Crazy Pineapple.

These variants are not mandatory for the initial release.

---

## 3. Player Management

### 3.1 Player Count

The game must support between 2 and 9 active players.

The player count may vary depending on the selected poker variant and its configured rules.

### 3.2 Player Types

The initial engine should define support for:

- Human players.
- AI-controlled players (future extension).

Human multiplayer should be supported from the initial implementation.

### 3.3 Player Attributes

Each player should conceptually maintain:

| Attribute | Description |
|---|---|
| Player ID | Unique player identifier |
| Player Name | Display name |
| Player Type | Human or AI |
| Chip Balance | Available chips |
| Current Bet | Chips committed during the current betting round |
| Total Contribution | Chips committed to the current hand |
| Hole Cards | Private cards |
| Player Status | Active, folded, all-in, eliminated |
| Turn Status | Whether the player can currently act |

### 3.4 Player Actions

Players must be able to perform the following actions when legally available:

- Fold.
- Check.
- Call.
- Bet.
- Raise.
- All-in.

The engine must validate every player action.

An invalid action must not modify the game state.

### 3.5 Player Elimination

A player with no remaining chips cannot participate in subsequent hands.

The engine must distinguish between:

- A player who is all-in during the current hand.
- A player who has been eliminated from the game.

An all-in player remains eligible to win the chips they have contributed to the applicable pot.

---

## 4. Card System

### 4.1 Standard Deck

The initial implementation will use a standard 52-card French playing-card deck.

The deck consists of:

**Four suits:**

- Hearts.
- Diamonds.
- Clubs.
- Spades.

**Thirteen ranks:**

- Ace.
- King.
- Queen.
- Jack.
- Ten.
- Nine.
- Eight.
- Seven.
- Six.
- Five.
- Four.
- Three.
- Two.

Jokers are excluded from the initial implementation.

### 4.2 Card Responsibilities

A card must represent:

- Suit.
- Rank.
- Equality and comparison behavior where appropriate.
- Human-readable representation.

Cards should be immutable after construction.

### 4.3 Deck Responsibilities

The deck manager must support:

- Deck initialization.
- Deck shuffling.
- Drawing cards.
- Tracking remaining cards.
- Resetting the deck.
- Preventing duplicate distribution.
- Detecting insufficient cards.

Randomization must use the C++ standard random-number facilities.

The random-number generator should be injectable or controllable in tests so that card distributions can be reproduced.

### 4.4 Card Distribution

Card distribution must be managed independently from player presentation.

The game engine must guarantee that a card cannot be distributed twice during the same hand.

---

## 5. Poker Hand Evaluation

### 5.1 Overview

Hand evaluation is one of the most important components of the application.

It must be independent of the selected user interface and betting mechanism.

The evaluator must determine the strongest valid five-card poker hand.

### 5.2 Hand Rankings

The engine must support the following standard hand rankings, from strongest to weakest:

| Rank | Hand | Description |
|---:|---|---|
| 9 | Straight Flush | Five consecutive cards of the same suit |
| 8 | Four of a Kind | Four cards of the same rank |
| 7 | Full House | Three of a kind and one pair |
| 6 | Flush | Five cards of the same suit |
| 5 | Straight | Five consecutive cards |
| 4 | Three of a Kind | Three cards of the same rank |
| 3 | Two Pair | Two different pairs |
| 2 | One Pair | One pair |
| 1 | High Card | No qualifying combination |

A Royal Flush (A, K, Q, J, 10 of the same suit) is not a separate category. It is the highest Straight Flush and is shown with the display name "Royal Flush" (DECISIONS.md D-05).

### 5.3 Evaluation Requirements

The evaluator must:

1. Identify the category of the hand.
2. Determine the relevant card ranks.
3. Determine tie-breaker values.
4. Compare two or more evaluated hands.
5. Identify equal hands.
6. Handle Ace-low straights correctly.
7. Support the relevant card-selection rules for each variant.

### 5.4 Variant-Specific Evaluation

**Texas Hold'em:**

Evaluate all available five-card combinations from two private cards and five community cards.

**Omaha:**

Evaluate only combinations containing exactly two private cards and three community cards.

**Five-Card Draw:**

Evaluate the five cards held by each player.

### 5.5 Hand Comparison

Hand comparison must follow this priority:

1. Hand category.
2. Primary combination ranks.
3. Secondary combination ranks.
4. Remaining kicker ranks.

If all comparison values are equal, the hands are tied.

Suits must not be used to break ties in standard poker hand evaluation.

---

## 6. Betting System

### 6.1 Betting Mechanisms

The engine should support configurable betting structures.

Initial supported configurations:

- No-Limit.
- Pot-Limit.
- Fixed-Limit.

The selected betting structure must be compatible with the selected poker variant.

### 6.2 Betting Actions

| Action | Description |
|---|---|
| Check | Continue without committing additional chips when no call is required |
| Call | Match the current amount required to continue |
| Bet | Commit chips when no previous bet exists in the round |
| Raise | Increase the current betting amount |
| Fold | Withdraw from the current hand |
| All-in | Commit all remaining chips |

### 6.3 Betting Rules

The betting engine must:

- Track the current bet.
- Track each player's contribution.
- Validate legal betting amounts.
- Enforce minimum raise requirements.
- Enforce available chip balances.
- Track players who have completed their action.
- Determine when a betting round is complete.
- Handle all-in situations.
- Prevent betting by folded players.

A player must not be required to contribute more chips than their available balance.

### 6.4 Blinds and Dealer Position

Texas Hold'em and Omaha must support:

- Dealer button.
- Small blind.
- Big blind.

The dealer position should rotate after each completed hand.

Five-Card Draw should support configurable opening and betting rules rather than assuming blind structures.

---

## 7. Pot Management

### 7.1 Main Pot

All eligible contributions must be collected into the main pot.

The main pot must be distributed to the eligible winner or winners.

### 7.2 Side Pots

The engine must support side pots when players have different all-in amounts.

Each pot must track:

- Total amount.
- Eligible players.
- Contribution boundaries.

A player cannot win a pot for which they are not eligible.

### 7.3 Split Pots

When multiple players have identical winning hands:

- The pot must be divided equally.
- Remainder chips must be distributed according to a documented deterministic rule.
- Side pots must be evaluated independently.

---

## 8. Game Lifecycle and State Management

### 8.1 Game States

The game engine should maintain explicit states.

| State | Responsibility |
|---|---|
| Waiting | Waiting for player setup |
| Initialized | Game configuration completed |
| Starting | Preparing a new hand |
| Dealing | Distributing cards |
| Pre-Flop | Initial betting |
| Flop | First three community cards |
| Turn | Fourth community card |
| River | Fifth community card |
| Draw | Card replacement in Five-Card Draw |
| Showdown | Evaluating remaining players |
| Settlement | Distributing pot |
| Completed | Hand completed |

The actual active states must depend on the selected poker variant.

### 8.2 State Transitions

The engine must only allow valid state transitions.

For example, Texas Hold'em must follow the correct sequence:

Starting → Dealing → Pre-Flop → Flop → Turn → River → Showdown → Settlement.

Some states may be skipped when a hand ends early because all but one player have folded.

### 8.3 Game Coordination

The GameEngine (engine layer) coordinates the hand lifecycle. The application layer (`GameService`) only translates interface requests into engine operations; it contains no poker rules.

Together they coordinate:

- Game initialization.
- Player registration.
- Variant selection.
- Deck management.
- Card distribution.
- Betting rounds.
- State transitions.
- Hand evaluation.
- Pot settlement.
- Starting subsequent hands.

Neither may contain the detailed implementation of every game rule; detailed rules live in the betting engine, pot manager, evaluator, and variant rules.

---

## 9. Multiplayer Architecture

### 9.1 Initial Multiplayer Support

The initial multiplayer implementation should support multiple human players participating in the same game.

The first milestone should implement local multiplayer, allowing players to take turns through a shared interface.

The architecture should avoid assumptions that all players share the same physical device.

### 9.2 Future Network Multiplayer

The architecture should allow future network-based multiplayer.

Potential features:

- Server-authoritative game state.
- Client-server communication.
- Player authentication.
- Session management.
- Player reconnection.
- Turn synchronization.
- Private card delivery.
- Game-state validation on the server.

The game engine must never trust client-submitted betting or card-distribution results.

### 9.3 Information Privacy

The engine must distinguish between public and private game information.

**Public information:**

- Community cards.
- Player names.
- Chip balances.
- Public betting actions.
- Pot amounts.
- Player status.

**Private information:**

- Individual players' hole cards.
- Private player-specific game information.

The interface must not reveal one player's private cards to other players during active gameplay.

---

## 10. User Interface Architecture

### 10.1 Command-Line Interface

The CLI is the first supported interface.

It should provide:

- Game creation.
- Poker variant selection.
- Player registration.
- Player turn display.
- Card representation.
- Betting options.
- Game-state information.
- Community card display.
- Winner announcement.
- Chip balance updates.
- Hot-seat privacy: before private cards are shown, clear the screen and show a "pass to Player X – press Enter" prompt. Only the acting player's cards are displayed (DECISIONS.md D-10).

The CLI should communicate with the game engine through a defined application interface.

### 10.2 Graphical User Interface

A GUI will be introduced in a later development phase.

Potential technologies:

- Qt.
- SFML.
- SDL.

The GUI should provide:

- Poker table visualization.
- Player seating.
- Playing-card graphics.
- Betting controls.
- Pot display.
- Game history.
- Player status.
- Animations and visual feedback.

The GUI must not contain poker rule implementations.

### 10.3 Interface Independence

Both interfaces must use the same underlying game engine.

A change in the interface must not change poker rules, hand evaluation, or betting calculations.

---

## 11. Proposed Software Architecture

The project should follow a layered modular architecture.

### 11.1 Domain Layer

Contains the core poker concepts:

- Card.
- Deck.
- Hand.
- Player.
- Pot.
- PokerHandRank.
- GameState.

### 11.2 Game Engine Layer

Contains the gameplay mechanisms:

- GameEngine.
- BettingEngine.
- PotManager.
- TurnManager.
- DealerManager.
- CardDealer.

### 11.3 Variant Rules Layer

Contains poker-specific rules:

- TexasHoldemRules.
- OmahaRules.
- FiveCardDrawRules.

Each variant should implement a common conceptual game-rules contract.

### 11.4 Application Layer

Coordinates application-level workflows:

- Game initialization.
- Player interaction.
- User commands.
- Game sessions.
- Interface communication.

### 11.5 Presentation Layer

Contains:

- CLI.
- GUI.
- Player-facing game information.
- Input and output formatting.

### 11.6 Testing Layer

Contains:

- Unit tests.
- Integration tests.
- Rule-validation tests.
- Game simulation tests.
- Regression tests.

---

## 12. Data Structures and Algorithms

The project should demonstrate appropriate use of C++ data structures.

| Requirement | Suggested structure |
|---|---|
| Card deck | Fixed-size array |
| Player collection | Vector |
| Community cards | Fixed-size array |
| Player lookup | Map or unordered map |
| Player identifiers | Unique identifier |
| Hand combinations | Arrays and vectors |
| Pot management | Structured collection |
| Game states | Enum-based state representation |
| Card randomization | Standard random engine |
| Hand comparison | Structured ranking and comparison |

### Algorithmic Requirements

The implementation should consider:

1. Deck shuffling.
2. Random card distribution.
3. Five-card combination generation.
4. Poker hand classification.
5. Hand-strength comparison.
6. Betting-round completion detection.
7. Side-pot calculation.
8. Winner determination.

Correctness is more important than premature optimization.

---

## 13. Error Handling and Validation

The system must handle invalid operations safely.

Examples:

- Insufficient cards in the deck.
- Duplicate player identifiers.
- Invalid player count.
- Invalid betting amounts.
- Attempting to check when a call is required.
- Attempting to raise without sufficient chips.
- Attempting to play after folding.
- Attempting to reveal private cards.
- Invalid game-state transitions.
- Insufficient cards for the selected variant.
- Invalid card replacement requests.

Errors should be handled explicitly and should not leave the game state partially modified.

---

## 14. Testing Strategy

Testing must be considered a core part of development.

### 14.1 Unit Testing

Each major component should be tested independently.

**Card tests:**

- Card creation.
- Suit and rank validation.
- Card equality.

**Deck tests:**

- Correct card count.
- Shuffling.
- Drawing.
- No duplicate cards.

**Hand evaluator tests:**

- All nine hand categories (Royal Flush is an Ace-high Straight Flush).
- Tie-breaker comparisons.
- Ace-low straights.
- Equal hands.
- Invalid card combinations.
- Variant-specific card selection.

**Betting tests:**

- Check.
- Call.
- Bet.
- Raise.
- Fold.
- All-in.
- Minimum raise.
- Betting-round completion.

**Pot tests:**

- Main pot.
- Side pots.
- Split pots.
- Multiple all-in players.
- Uncalled excess bets.

### 14.2 Integration Testing

Test complete game flows:

- Two-player Texas Hold'em.
- Nine-player Texas Hold'em.
- Omaha with multiple players.
- Five-Card Draw.
- All players folding except one.
- Multiple players reaching showdown.
- All-in and side-pot scenarios.
- Tied winning hands.

### 14.3 Simulation Testing

The system should support automated game simulations.

Simulation should help identify:

- Invalid game states.
- Incorrect chip accounting.
- Duplicate card distribution.
- Incorrect hand evaluation.
- Betting-round deadlocks.
- Incorrect pot distribution.

### 14.4 Testing Principle

A completed hand must always satisfy chip accounting:

**Total chips before the hand = Total chips after settlement.**

No chips should be created or lost during normal game execution.

---

## 15. Non-Functional Requirements

### 15.1 Maintainability

- Keep components modular.
- Avoid duplicated poker rules.
- Maintain consistent naming conventions.
- Document public interfaces.
- Use clear ownership of game-state changes.

### 15.2 Performance

The engine should handle nine players without noticeable delays during normal gameplay.

Hand evaluation should be efficient enough for repeated game simulations.

### 15.3 Portability

The core engine should be platform-independent.

The project should support:

- Linux.
- Windows.
- macOS.

### 15.4 Reliability

The game engine must preserve valid game state throughout the game lifecycle.

### 15.5 Security

For future online multiplayer:

- The server must be authoritative.
- Private cards must remain private.
- Random card generation must not be controlled by clients.
- Betting actions must be validated by the server.

---

## 16. Development Roadmap

The development phases, order, deliverables, and acceptance criteria are defined in DEVELOPMENT_ROADMAP.md, which is the single source of truth. This document does not duplicate them.

## 17. Initial MVP Definition

Per DECISIONS.md D-02, the first playable milestone is **Texas Hold'em (No-Limit) in the CLI with hot-seat multiplayer for 2–9 players**. Omaha and Five-Card Draw are subsequent milestones that reuse the same engine.

The first playable milestone must contain:

- Standard 52-card deck.
- Texas Hold'em.
- Two to nine players.
- Human hot-seat multiplayer with the pass-to-player privacy prompt.
- CLI.
- Card distribution.
- Hand evaluation.
- Betting actions (No-Limit).
- Pot management, including side pots.
- Winner determination.
- Chip settlement.
- Automated tests.

The GUI, Omaha, Five-Card Draw, and online multiplayer are subsequent milestones.

### MVP Acceptance Criteria

The MVP is considered complete when:

1. Players can create a Texas Hold'em game.
2. Players can join the game (2–9).
3. The deck can be initialized and shuffled.
4. Cards are distributed correctly.
5. Players can perform legal actions.
6. Invalid actions are rejected without changing state.
7. Betting rounds finish correctly.
8. Poker hands are evaluated correctly.
9. Side pots are calculated correctly.
10. Winners are determined correctly.
11. Ties are handled correctly.
12. Chips are distributed correctly.
13. The game can start another hand, and the session ends when one player holds all chips (freezeout, D-07).
14. Private cards are never shown without the pass-to-player prompt.
15. Automated tests pass.

---

## 18. Explicitly Out of Scope for Initial Development

The following features should not delay the initial engine:

- Real-money gambling.
- Payment processing.
- Cryptocurrency integration.
- Online tournaments.
- Player accounts.
- Chat systems.
- Advanced AI.
- Cloud infrastructure.
- Persistent database storage.
- Spectator mode.
- Mobile applications.

These may be considered after the core engine is stable.

---

## 19. Architectural Constraints

The following constraints must be respected throughout development:

1. Poker rules must not be implemented inside CLI or GUI classes.
2. Card representation must be independent of presentation.
3. Hand evaluation must be independent of betting logic.
4. Betting calculations must be independent of UI input.
5. Each poker variant must own its specific game rules.
6. Shared poker functionality must not be duplicated between variants.
7. Game-state transitions must be validated.
8. Private player information must not be exposed through public game-state interfaces.
9. All chip transactions must preserve accounting integrity.
10. Components should be testable independently.
11. The core engine must not depend on a specific GUI framework.
12. New poker variants should be addable without rewriting the core card and player systems.

---

## 20. Definition of Success

The project will be considered successful when it demonstrates:

- A reusable C++ poker engine.
- Correct implementation of multiple poker variants.
- Proper application of object-oriented principles.
- Effective separation of responsibilities.
- Accurate poker hand evaluation.
- Reliable betting and pot management.
- Working human multiplayer gameplay.
- CLI and GUI compatibility.
- Comprehensive automated testing.
- An architecture capable of supporting future network and AI functionality.

**Final Design Principle:**

The poker engine is the product. The CLI and GUI are simply different ways to interact with it.

The architecture should make it possible to introduce a new poker variant, a new interface, or a new player type without fundamentally redesigning the existing engine.

---

**End of GAME_DESIGN.md**