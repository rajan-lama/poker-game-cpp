# CLASS_DESIGN.md

# Modular Poker Game Engine – C++

**Document Version:** 1.0  
**Status:** Initial Class Specification  
**Architecture Reference:** ARCHITECTURE.md  
**Rules Reference:** GAME_RULES.md  
**Implementation:** Not started

---

# 1. Introduction

## 1.1 Purpose

This document defines the class-level design of the modular poker game engine.

It describes:

- Classes and their responsibilities.
- Attributes and data types.
- Public and private methods.
- Class relationships.
- Inheritance and composition.
- Object ownership.
- Interface contracts.
- Data-flow between components.

The objective is to provide enough detail for implementation without making assumptions during coding.

## 1.2 Design Principles

The class design must follow:

1. Single Responsibility Principle.
2. Composition over inheritance.
3. Encapsulation.
4. Dependency Inversion.
5. Explicit ownership.
6. Minimal public interfaces.
7. Immutable value objects where appropriate.
8. Separation between game rules and game execution.

## 1.3 Naming Conventions

| Element   | Convention       | Example       |
| --------- | ---------------- | ------------- |
| Class     | PascalCase       | GameEngine    |
| Interface | I + PascalCase   | IGameRules    |
| Method    | camelCase        | startGame     |
| Variable  | camelCase        | chipBalance   |
| Enum      | PascalCase       | PlayerStatus  |
| Constant  | UPPER_SNAKE_CASE | MAX_PLAYERS   |
| Namespace | lowercase        | poker::domain |

---

# 2. Core Domain Classes

The domain layer contains objects that represent the fundamental concepts of poker.

## 2.1 Card

**Responsibility:** Represent an individual playing card.

### Attributes

| Attribute | Type | Access  |
| --------- | ---- | ------- |
| suit      | Suit | Private |
| rank      | Rank | Private |

### Public Methods

| Method   | Responsibility                      |
| -------- | ----------------------------------- |
| getSuit  | Return card suit                    |
| getRank  | Return card rank                    |
| equals   | Compare card equality               |
| toString | Return readable card representation |

### Design Decisions

- Card objects should be immutable.
- Card construction must validate rank and suit.
- Card equality should compare both rank and suit.
- Suit must not determine poker hand strength.

**Relationships:**

- Deck contains Card objects.
- Hand contains Card objects.
- HandEvaluator reads Card objects.

## 2.2 Deck

**Responsibility:** Manage the standard 52-card deck.

### Attributes

| Attribute      | Type                       | Access  |
| -------------- | -------------------------- | ------- |
| cards          | Fixed-size card collection | Private |
| nextCardIndex  | Integer                    | Private |

### Public Methods

| Method         | Responsibility                       |
| -------------- | ------------------------------------ |
| initialize     | Create a complete deck               |
| shuffle        | Randomize undealt cards using an injected IRandomProvider (Fisher–Yates) |
| stacked        | Static factory: build a deck with given cards on top (tests, scenarios) |
| drawCard       | Return the next available card       |
| remainingCards | Return the number of available cards |
| reset          | Restore a complete deck              |

### Private Responsibilities

- Validate deck initialization.
- Track the next available card.
- Prevent drawing unavailable cards.
- Ensure no duplicate cards exist.

### Design Decisions

The deck should own its card collection.

It should not know:

- Which player receives a card.
- Which variant is being played.
- Which betting round is active.

Card distribution is the responsibility of the dealing component.

## 2.3 Hand

**Responsibility:** Represent a collection of cards.

### Attributes

| Attribute | Type            | Access  |
| --------- | --------------- | ------- |
| cards     | Card collection | Private |

### Public Methods

| Method     | Responsibility                |
| ---------- | ----------------------------- |
| addCard    | Add an allowed card           |
| removeCard | Remove a card when permitted  |
| getCards   | Provide read-only card access |
| size       | Return card count             |
| clear      | Remove all cards              |
| contains   | Check whether a card exists   |

### Usage

Hand is a plain collection of cards, used for a player's private cards and for community cards. An evaluated five-card combination is a separate value (`HandEvaluationResult::selectedCards`), not a Hand.

### Design Decisions

Hand should not independently decide whether a combination is a Royal Flush or Full House.

That responsibility belongs to HandEvaluator.

## 2.4 Player

**Responsibility:** Represent a poker participant.

### Attributes

| Attribute         | Type         | Access  |
| ----------------- | ------------ | ------- |
| playerId          | PlayerId     | Private |
| name              | String       | Private |
| playerType        | PlayerType   | Private |
| chipBalance       | ChipAmount   | Private |
| hand              | Hand         | Private |
| handStatus        | HandStatus   | Private |
| seatStatus        | SeatStatus   | Private |

### Public Methods

| Method         | Responsibility                            |
| -------------- | ----------------------------------------- |
| getId          | Return player identifier                  |
| getName        | Return player name                        |
| getChipBalance | Return available chips                    |
| getHandStatus  | Return status in the current hand         |
| getSeatStatus  | Return status at the table                |
| getHand        | Provide permitted hand access             |
| isActive       | Determine whether player is participating |
| isAllIn        | Determine all-in status                   |
| isFolded       | Determine folded status                   |

### State Changes

Player exposes no public mutators (DECISIONS.md D-16). Its mutators (`debitChips`, `creditChips`, `setHandStatus`, `setSeatStatus`, `resetForNewHand`, and access to the mutable hand) are private. `GameEngine`, `BettingEngine` and `PotManager` are named as friends through forward declarations only. Player enforces the invariants itself: only a seated, Active player may commit chips, never more than the balance, and Folded/AllIn cannot return to Active within a hand. Unit tests use a test-only accessor (`tests/fixtures/PlayerTestAccess.hpp`). Chip, status, and card changes are made only by engine components (GameEngine, BettingEngine, PotManager), through `friend` declarations or a narrow access type.

Per-hand contributions (current bet, total contribution) are tracked only by the BettingEngine and PotManager ledger, never on Player.

The player must not independently decide whether a betting action is legal.

---

# 3. Enumerations and Value Objects

Enums and value objects should be used to prevent invalid or ambiguous data.

## 3.1 Suit

Possible values:

- Hearts.
- Diamonds.
- Clubs.
- Spades.

## 3.2 Rank

Possible values:

- Two through Ten.
- Jack.
- Queen.
- King.
- Ace.

## 3.3 HandStatus and SeatStatus

Per-hand and per-session state are separate enums.

**HandStatus** (reset every hand):

| Status | Description                              |
| ------ | ---------------------------------------- |
| Active | Participating in the current hand        |
| Folded | Withdrawn from the current hand          |
| AllIn  | No remaining chips available for betting |

**SeatStatus** (persists across hands):

| Status     | Description                                      |
| ---------- | ------------------------------------------------ |
| Seated     | Playing in the session                           |
| Eliminated | Out of chips; cannot return (freezeout, D-07)    |
| SittingOut | Temporarily not participating (post-MVP)         |

## 3.4 PlayerType

- Human.
- AI.

## 3.5 GameVariant

- TexasHoldem.
- Omaha.
- FiveCardDraw.

## 3.6 GamePhase

- Waiting.
- Starting.
- Dealing.
- PreFlop.
- Flop.
- Turn.
- River.
- FirstBettingRound (Five-Card Draw).
- Draw.
- SecondBettingRound (Five-Card Draw).
- Showdown.
- Settlement.
- Completed.

The active phases and the valid transitions between them are defined per variant as a transition table. Pausing is not part of the MVP.

## 3.7 BettingActionType

- Fold.
- Check.
- Call.
- Bet.
- Raise.
- AllIn.

## 3.8 BettingStructure

- NoLimit.
- PotLimit.
- FixedLimit.

## 3.9 HandCategory

- HighCard.
- OnePair.
- TwoPair.
- ThreeOfAKind.
- Straight.
- Flush.
- FullHouse.
- FourOfAKind.
- StraightFlush (an Ace-high straight flush is displayed as "Royal Flush"; DECISIONS.md D-05).

## 3.10 ChipAmount

ChipAmount should be represented using an integer-based numeric type.

Floating-point values should not be used for chip accounting.

`ChipAmount` is a non-negative strong type wrapping `std::int64_t`. The smallest denomination is 1 chip; the maximum is the `int64_t` maximum. The constructor throws on a negative value (programmer error); `tryCreate` returns a `Result` for user-supplied values. `tryAdd` reports `Overflow` and `trySubtract` reports `Insufficient`, so a balance can never go negative or wrap.

The system must define:

- Minimum chip denomination.
- Maximum supported chip amount.
- Overflow validation.
- Valid chip transfers.

## 3.10a GameConfig

`GameConfig` (domain layer) holds the settings listed in GAME_RULES.md §11: variant, betting structure, player limits, starting chips, blinds, ante, Fixed-Limit parameters, draw limit, and an optional recorded random seed. `GameConfig::defaultsFor(variant)` applies the default betting structure (D-03). `validate()` returns the first violated rule as a `ConfigError` and must be called before a hand starts. `PlayerId` is a small strong type (`poker/domain/PlayerId.hpp`); uniqueness is enforced at player registration.

## 3.11 HandEvaluationResult

This value object represents the result of evaluating a poker hand.

### Attributes

| Attribute       | Type                    |
| --------------- | ----------------------- |
| category        | HandCategory            |
| comparisonRanks | Ordered rank collection |
| selectedCards   | Five-card collection    |

### Responsibilities

- Store the evaluated hand category.
- Store tie-breaker information.
- Provide immutable evaluation results.
- Provide a display name: an Ace-high straight flush is shown as "Royal Flush"; an Ace-low straight has five as its high card.

---

# 4. Player Action Classes

## 4.1 PlayerAction

**Responsibility:** Represent a requested player action.

### Attributes

| Attribute  | Type                |
| ---------- | ------------------- |
| playerId   | PlayerId            |
| actionType | BettingActionType   |
| amount     | Optional ChipAmount |

### Public Methods

- getPlayerId.
- getActionType.
- getAmount.

PlayerAction should be an immutable request object. `Raise` carries `raiseTo`, the **total** bet level, never an increment. It is a plain value type (a struct or a `std::variant` of Fold, Check, Call, Bet, Raise, and AllIn alternatives); there is no command class hierarchy (DECISIONS.md D-15). The Five-Card Draw variant adds a discard-selection action.

## 4.2 BettingResult

**Responsibility:** Represent the outcome of processing a player action.

### Attributes

- Success status.
- Error information.
- Amount committed.
- Updated betting information.

A rejected action must not partially modify game state. Results use the project `Result<T, E>` type.

## 4.3 Player Action Processing

The action flow should be:

1. Presentation receives player input.
2. Application layer creates PlayerAction.
3. BettingEngine validates the action.
4. BettingEngine processes the action.
5. Game state is updated.
6. Game events are generated.
7. Presentation receives the resulting information.

---

# 5. Game Engine Classes

## 5.1 GameEngine

**Responsibility:** Coordinate the complete poker game.

### Implemented state

| Attribute       | Type                                  |
| --------------- | ------------------------------------- |
| config          | GameConfig                            |
| players         | Players in seat order                 |
| random          | Injected IRandomProvider (owned)      |
| dealerManager   | DealerManager                         |
| betting         | BettingEngine (contribution ledger)   |
| deck, community | Deck and the community Hand           |
| phase           | GamePhase                             |
| positions       | Dealer and blind seats of the hand    |

The variant rules (`rules::IGameRules`, §7) supply the dealing counts and the showdown card-use rule.

### Public Methods

| Method                | Responsibility                                                              |
| --------------------- | --------------------------------------------------------------------------- |
| `create`              | Validate the configuration and players; seat players clockwise              |
| `startHand`           | Place or move the button, collect antes and blinds, shuffle, deal, open pre-flop betting |
| `processAction`       | Validate and apply a player action, then advance the hand as far as it can go |
| `publicView`          | Public view with no private cards                                           |
| `playerView`          | Public view plus the viewer's own hole cards and, on their turn, their legal actions |
| `phase`, `handNumber`, `currentPlayer`, `isSessionOver` | Read-only queries              |

`startHand` returns `Result<Events, EngineError>`; `processAction` returns `Result<Events, ActionError>`. On success the result holds the events produced; on failure there is no state change.

### Hand flow

1. `startHand` posts antes, deals, posts blinds, and stops at the first player to act.
2. After every action `processAction` continues the hand: next player, or, when the betting round is complete, the next street with a new round.
3. When fewer than two players can still bet (everyone else is all-in), the remaining streets are dealt immediately with no betting.
4. After the river round, or after an all-in runout, the engine evaluates every remaining hand (`ShowdownEvaluator`; Omaha uses exactly two hole cards), builds the pots (`PotManager`), pays them, marks players with no chips Eliminated, and reaches `Completed`.
5. If all but one player fold, the hand ends at once: the last player takes the pots, no hands are revealed.

The caller never advances phases; there is no public `advancePhase()`.

### Design Decisions

GameEngine coordinates other components.

It must not:

- Implement hand-ranking algorithms (EvaluationLayer).
- Implement betting calculations (BettingEngine).
- Implement pot arithmetic (PotManager).
- Directly render the CLI.
- Contain variant-specific dealing algorithms (dealing counts come from the variant rules).

Five-Card Draw is played through the same lifecycle: after the first betting round the engine enters the `Draw` phase and each remaining player, left of the dealer, calls `processDraw(player, discards)` (up to `maxDrawCards`, validated; a rejected exchange changes nothing). Discards go to a muck; replacements come off the stock, and if the stock runs short the muck is reshuffled into it with `Deck::returnToStock` (D-08). Replacement cards travel in a private `DrawCardsReceived` event; the public `PlayerDrew` event carries only the count.

## 5.2 GameState

**Responsibility:** Maintain the current game information.

In Phase 3 the authoritative state is private to `GameEngine` (players, deck, community cards, phase, positions, current seat). It is extracted into a separate `GameState` class when betting and pot state make the engine too large. Nothing outside the engine can read or change it. The outside world sees two read-only snapshots:

- `PublicGameView`: hand number, phase, community cards, each player's name, chips, statuses, card **count**, blind/dealer markers, and the current player. It contains no private cards. Hole cards appear only as `revealedCards` for players still in the hand after a showdown (D-09); they are never revealed when a hand ends because everyone else folded.
- `PlayerGameView`: the public view plus the requesting player's own hole cards.

The full internal state must never be sent directly to a player-facing interface.

### Events

Each operation returns the events it produced (`GameEvent`). An event is either public or addressed to one player. `PrivateCardsDealt` carries hole cards and is addressed to their owner only. Other events: `HandStarted`, `ForcedBetPosted` (ante, small blind, big blind, with the amount actually posted), `PhaseChanged`, `CommunityCardsRevealed`, `PlayerToAct`, `PlayerActed`, `ShowdownStarted` (public: showdown reveals remaining hands, with hand names), `HandEndedWithoutShowdown`, `UncalledBetReturned`, `PotAwarded`, `PlayerEliminated`, `HandCompleted`.

## 5.3 GameController (retired)

The former `GameController` is retired (DECISIONS.md D-15). Turn dispatch is handled by GameEngine with TurnManager. Application-level request handling is the role of `GameService` (section 9).

## 5.4 TurnManager

**Responsibility:** Determine the order of player actions.

`TurnManager` is stateless: it works on a `SeatMask` of the seats that can currently act (seated, not folded, not all-in), so folded and all-in players are never chosen.

### Methods (all static)

- `firstToActPreFlop(canAct, positions)`: the first able seat after the big blind. Heads-up this is the dealer (small blind).
- `firstToActPostFlop(canAct, dealer)`: the first able seat after the dealer. Heads-up this is the big blind, so the dealer acts last.
- `nextToAct(canAct, current)`: the next able seat after `current`.

### Rules

- Skip folded players.
- Skip players who are all-in.
- Do not skip active players who owe a response (the BettingEngine decides who still owes a response).
- Respect heads-up betting order.

Whether a betting round is **complete** depends on bets and is decided by the BettingEngine, not by TurnManager. Dealer rotation belongs to DealerManager.

## 5.5 BettingEngine

**Responsibility:** Validate and apply betting actions, and own the contribution ledger (D-16).

### State (per hand)

- Per seat: contribution to the current round, contribution to the whole hand (antes, blinds, bets), the bet level at the seat's last action, whether the seat has acted, and whether it still owes a response.
- Current bet level, last full raise increment, last full raise level, fixed bet size, number of bets this round.
- The current actor.
- Settings (`BettingRules`): structure, minimum bet (big blind), fixed-limit configuration.

### Public interface

| Method | Responsibility |
| --- | --- |
| `beginHand` | Clear the ledger; collect antes (a short stack pays what it has and is all-in) |
| `beginPreFlopRound` | Post blinds (a short blind posts all-in), set the bet level to the full big blind, find the first actor |
| `beginPostFlopRound` | Start a round with no wager; first actor is left of the dealer |
| `apply(players, seat, action)` | Validate and apply an action. Returns `ActionOutcome` or an `ActionError`. A rejected action changes nothing |
| `legalActions(players, seat)` | Which actions are allowed and the bet/raise amount ranges, already limited by the stack |
| `currentActor`, `isRoundComplete` | Whose turn it is; whether everyone who must respond has |
| `currentBet`, `amountToCall`, `roundContribution`, `handContribution(s)`, `totalPot`, `minimumRaiseIncrement`, `betsInRound` | Read-only ledger queries |

Actions are planned first (no mutation) and then applied, so validation failures can never leave a half-applied action.

### Rules implemented

- **No-Limit:** minimum bet is the big blind; minimum raise-to is the current bet plus the last full raise; maximum is the stack.
- **Pot-Limit:** maximum raise-to = current bet + pot + amount to call (D-13); maximum bet = pot. The pot includes antes and blinds.
- **Fixed-Limit:** bets and raises are exactly one bet size; the round is capped after `maxBetsPerRound` bets, counting the big blind pre-flop as the first; the cap is lifted heads-up unless configured otherwise (D-11).
- **All-in:** a player may always go all-in within the structure's maximum. An all-in below the minimum is a *short* bet or raise: it moves the bet level but does not change the minimum raise.
- **Reopening (D-04):** a full raise makes everyone respond again. After a short raise, a player who already acted may only call or fold (`BettingNotReopened`) unless the bet level has risen by at least one full increment since that player's last action, so several short raises can add up to a reopening.
- **Completion:** the round is complete when no seat owes a response. A lone player who can still act with nothing to call is not asked to act.

### Design Decisions

The BettingEngine does not deal cards, choose phases, or award pots. It moves chips only between a player's stack and the ledger, and sets the Folded and AllIn statuses. Side pots and uncalled-bet returns are computed from `handContributions()` by the PotManager (Phase 5).

**Integration status:** `GameEngine` runs every hand through the BettingEngine and PotManager (Phase 5). The BettingEngine uses `TurnManager::nextToAct` to pick the next responder.

## 5.6 PotManager

**Responsibility:** Turn the contribution ledger into pots, decide who wins each, and pay them.

PotManager is stateless. All of its calculation is in pure static functions; only `pay` changes stacks (it is a friend of `Player`, D-16).

### Methods (all static)

- `calculate(contributions, folded)`: returns a `PotBreakdown`: the **uncalled return** (what the single highest contributor put in above the second highest), then **main and side pots** with one pot per distinct contribution level of a player who has not folded. Each pot has its own eligibility list. Chips from folded players stay in the pots they reach.
- `settle(breakdown, hands, dealerSeat)`: for each pot, picks the best hand among its eligible seats (a pot with one eligible seat needs no hand), splits ties equally, and gives odd chips one at a time to the tied winners clockwise from the first seat left of the dealer (D-06), independently per pot. Verifies that payouts equal what was contributed.
- `pay(players, payouts)`: credits the stacks.

### Design Decisions

Each pot maintains its own eligibility list. A folded player is never eligible.

Settlement uses the hand evaluator and comparator to determine winners. `ShowdownEvaluator` supplies the best hand per player: any five cards for Hold'em, exactly two hole plus three board cards for Omaha.

An unmatched excess is an **uncalled bet returned to its owner**, never a pot with a single eligible player (GAME_RULES.md §8.6).

---

# 6. Hand Evaluation Classes

## 6.1 HandEvaluator

**Responsibility:** Identify the best valid poker hand.

### Attributes

- None. The evaluator is stateless.

### Methods

All methods are static; the evaluator is stateless.

- `evaluate(five cards)`: rank exactly five cards. Throws on a repeated card (programmer error).
- `bestOf(cards)`: the best five-card hand from any five of N ≥ 5 cards (Texas Hold'em). Returns `Result<HandEvaluationResult, EvaluationError>` with `TooFewCards` or `DuplicateCard`.
- `bestOfCandidates(candidates)`: the best hand among explicit five-card combinations supplied by the variant rules (Omaha). Returns `NoCandidates` for an empty list.

Category detection (straight, flush, groups of equal ranks) is private to the implementation.

The evaluator must not access player chip balances or modify game state.

## 6.2 HandComparator

**Responsibility:** Compare evaluated poker hands.

### Methods

- `compare(first, second)`: category first, then comparison ranks in order. Suits are never used.
- `determineWinners(hands)`: indices of every hand tied for the strongest (used for split pots).

### Comparison Output

The comparator should return one of:

- First hand wins.
- Second hand wins.
- Hands are equal.

## 6.3 Evaluation Responsibilities

The evaluator ranks five-card combinations and finds the best five-card hand within a candidate set. It does not decide which cards a variant allows.

The variant rules supply the legal candidate combinations (DECISIONS.md D-15, ARCHITECTURE.md §6.4):

Texas Hold'em:

- Any five cards from the available seven.

Omaha:

- Exactly two private cards and three community cards.

Five-Card Draw:

- The final five private cards.

---

# 7. Variant Rules Classes

## 7.1 IGameRules

**Status:** Implemented (DECISIONS.md D-22) in `include/poker/rules/`: `CommunityCardRules` (Hold'em, Omaha) and `FiveCardDrawRules`, created by `makeRules(variant)`.

**Responsibility:** Define the common poker variant contract.

Conceptual operations:

- getVariant.
- getInitialPrivateCardCount.
- getInitialPhase.
- getNextPhase.
- getCommunityCardCount.
- getBettingConfiguration.
- getEvaluationSelectionPolicy.
- validatePlayerCount.
- getDrawConfiguration.

The interface should expose only operations that are genuinely common to supported variants.

### Important Design Decision

Do not put all poker behavior into one enormous interface.

If dealing, betting, and evaluation-selection behavior require different implementations, separate interfaces or policies should be introduced.

## 7.2 TexasHoldemRules

Responsibilities:

- Define two private cards.
- Define community card sequence.
- Define four betting rounds.
- Define Hold'em card selection.
- Define blind configuration.

## 7.3 OmahaRules

Responsibilities:

- Define four private cards.
- Define community card sequence.
- Define Pot-Limit configuration.
- Enforce exact two-private and three-community selection.

## 7.4 FiveCardDrawRules

Responsibilities:

- Define five private cards.
- Define discard phase.
- Define replacement limits.
- Define betting phases.
- Define draw-specific hand evaluation.

---

# 8. Dealer and Distribution Classes

## 8.1 DealerManager

**Responsibility:** Manage the dealer button and blind positions.

Pure position logic over a `SeatMask` of participating seats; it knows nothing about cards or chips.

### Methods

- `assignDealer(participating, startingSeat)`: place the first button on `startingSeat`, or the next participating seat.
- `rotateDealer(participating)`: move the button to the next participating seat (moving button, D-07), even if the previous holder was eliminated.
- `blindPositions(participating)`: dealer, small blind, big blind. With exactly two participants the dealer is the small blind (D-17); otherwise the small blind is the next participant after the dealer and the big blind the next after that.
- `dealer()`: the current button seat, if assigned.

Errors (`PositionError`): `NotEnoughPlayers`, `InvalidSeat`, `NoDealerAssigned`.

## 8.2 CardDealer

**Responsibility:** Distribute cards from a deck into hands.

### Methods (all static)

- `dealPrivateCards(deck, hands, cardsPerPlayer)`: one card at a time around the given order (left of the dealer, ending with the dealer).
- `dealCommunityCards(deck, community, count)`: burns one card, then deals `count` cards. Burned cards are never exposed.

Each operation checks that it can complete before dealing, so a failed call leaves the deck and hands unchanged (`DeckExhausted`, `HandFull`, `InvalidArgument`). Replacement dealing for Five-Card Draw is added in Phase 9.

### Design Decisions

CardDealer must not decide which player wins.

It works on `Hand&` references supplied by the engine and so needs no access to Player internals. How many cards each variant deals comes from the variant rules.

---

# 9. Application Layer Classes

MVP scope: `GameService` is the only required application class. It plays the role of the retired `GameController`. `GameSession` and `PlayerActionService` are introduced only when multiple concurrent sessions or networking require them.

## 9.1 GameSession

**Responsibility:** Represent an individual game session.

### Attributes

- Session identifier.
- GameEngine instance.
- Session configuration.
- Session status.

### Methods

- createSession.
- startSession.
- pauseSession.
- resumeSession.
- endSession.

A session owns its corresponding game instance.

## 9.2 GameService

**Responsibility:** Expose game operations to the presentation layer.

### Methods

- createGame.
- addPlayer.
- startGame.
- submitAction.
- getPublicGameView.
- getPlayerGameView.
- getAvailableActions.

It must not implement poker rules.

## 9.3 PlayerActionService

**Responsibility:** Coordinate player action requests.

### Methods

- submitPlayerAction.
- validatePlayerIdentity.
- validateTurnOwnership.
- retrieveActionResult.

The BettingEngine remains responsible for actual betting legality.

---

# 10. Presentation Interfaces

## 10.1 IGameView

**Responsibility:** Define the information required by a presentation implementation.

Conceptual operations:

- displayGameState.
- displayPlayerInformation.
- displayCommunityCards.
- displayAvailableActions.
- displayGameEvent.
- displayWinner.

## 10.2 IPlayerInput

**Responsibility:** Obtain human input for a hot-seat game.

Implemented operations (`interfaces/cli/IPlayerInput.hpp`):

- `confirmHandover(playerName)`: wait until the named player holds the device; false means quit or end of input.
- `readCommand(prompt)`: read one command line; empty at end of input.
- `confirmNextHand()`: whether to deal another hand.

`StdinPlayerInput` reads a stream; tests use scripted implementations.

### Computer player (`application`)

`chooseBotMove(PlayerGameView, GameVariant)` returns an `engine::ActionKind` or a `BotDraw`. It is a free function with no state (DECISIONS.md D-29); the CLI and `WebApi` apply the move through the engine like a human's. `BotPolicy` holds what `trainPolicy` learned by self-play (D-30) and, when given, chooses the betting moves.

## 10.3 CLI Implementation

Implemented in `interfaces/cli/` as the library `poker_cli_lib` (namespace `poker::cli`) plus the thin executable `poker_cli`. The engine is the only owner of rules; the CLI prints, reads, and forwards actions. `IGameView` as a separate interface was not needed for one front end; it is introduced if the GUI needs to share a contract.

| Class | Responsibility |
| --- | --- |
| `CliApplication` | The hot-seat loop: deal a hand, hand over the device, show the screen, read and forward actions, show results |
| `CliRenderer` | Formats public tables, the viewer's private section, narrated events, standings and error messages. Only `privateSection` prints hole cards |
| `parseCommand` | Text to action (`fold`, `check`, `call`, `bet N`, `raise N`, `allin`, `help`, `quit`); text handling only |
| `CliOptions` | Command-line options to `GameConfig` and player registrations |
| `IPlayerInput`, `StdinPlayerInput` | Input abstraction and its terminal implementation |

Privacy (D-10): when the player to act changes (and at the start of every hand), the screen is cleared and only the hand-over prompt is shown; after the player confirms, it is cleared again and that player's screen is drawn. Narration of other players' actions is public information only. The previous player's action is shown on the next player's screen. Showdown cards are shown only through the engine's showdown event.

Rejected actions are explained and the player is asked again; the engine state is untouched. `--no-clear` replaces screen clearing with a separator and is for logs and testing only.

## 10.4 GUI Implementation

The GUI should implement the same application-facing contracts.

Responsibilities:

- Render the poker table.
- Display cards.
- Display player information.
- Provide action controls.
- Display game events.

---

# 11. Randomization Interface

## 11.1 IRandomProvider

**Responsibility:** Abstract randomization used by the deck.

### Methods

- nextBelow(bound): a uniformly distributed value in [0, bound).

The interface is deliberately generic and independent of domain types. `Deck` implements the shuffle on top of it and receives the provider as an argument to `shuffle`, so it holds no reference that could outlive the provider.

### Implementations

Production:

- Standard random-number provider.

Testing:

- Deterministic random-number provider.

Predetermined card orders for tests are built with `Deck::stacked(cards)`, not with a provider.

Shuffling uses an in-project Fisher–Yates algorithm, and `SeededRandomProvider` uses `std::mt19937_64` with its own rejection sampling, so a recorded seed reproduces the same deal on any standard library (DECISIONS.md D-14).

The deck must not depend directly on a particular random-number implementation.

---

# 12. Class Relationships

## 12.1 Composition

The following relationships should use composition or explicit ownership:

- GameEngine manages game engine components.
- Player contains a Hand.
- Deck owns its cards.
- GameSession owns a GameEngine.
- GameState maintains player and pot state.
- Pot owns its eligibility and contribution information.

## 12.2 Inheritance

Inheritance should be restricted to interchangeable behavior.

Recommended inheritance relationships:

- TexasHoldemRules implements IGameRules.
- OmahaRules implements IGameRules.
- FiveCardDrawRules implements IGameRules.
- CLI implements presentation interfaces.
- GUI implements presentation interfaces.
- Random providers implement IRandomProvider.

Player should not require separate HumanPlayer and AIPlayer subclasses unless their behavior actually requires different polymorphic implementations.

## 12.3 Associations

- HandEvaluator reads Hand information.
- BettingEngine operates on game and player state through controlled operations.
- PotManager manages Pot objects.
- TurnManager coordinates Player eligibility.
- GameService communicates with GameEngine.
- Presentation communicates with GameService.

---

# 13. Class Relationship Diagram

The following diagram illustrates the primary relationships.

```mermaid
classDiagram
    class GameEngine
    class GameState
    class Player
    class Card
    class Deck
    class Hand
    class Pot
    class BettingEngine
    class PotManager
    class TurnManager
    class HandEvaluator
    class HandComparator
    class CardDealer
    class DealerManager
    class IGameRules
    class TexasHoldemRules
    class OmahaRules
    class FiveCardDrawRules
    class GameService
    class GameSession
    class IRandomProvider

    GameSession *-- GameEngine
    GameEngine *-- GameState
    GameEngine *-- BettingEngine
    GameEngine *-- PotManager
    GameEngine *-- TurnManager
    GameEngine *-- HandEvaluator
    GameEngine *-- CardDealer
    GameEngine *-- DealerManager

    GameState o-- Player
    GameState o-- Pot
    Player *-- Hand
    Hand o-- Card
    Deck *-- Card
    Pot --> Player

    GameEngine --> IGameRules
    IGameRules <|.. TexasHoldemRules
    IGameRules <|.. OmahaRules
    IGameRules <|.. FiveCardDrawRules

    HandEvaluator --> HandComparator
    CardDealer --> Deck
    Deck --> IRandomProvider
    GameService --> GameSession
```

---

# 14. Ownership and Memory Management

## 14.1 Ownership Rules

| Object        | Ownership                                       |
| ------------- | ----------------------------------------------- |
| GameSession   | Owns GameEngine                                 |
| GameEngine    | Owns its specialized components                 |
| GameState     | Owns or manages game entities                   |
| Player        | Owns its private Hand                           |
| Deck          | Owns card collection                            |
| PotManager    | Owns active Pot collection                      |
| HandEvaluator | Uses non-owning references to evaluation inputs |
| GameService   | Uses managed session references                 |
| Presentation  | Does not own game-state entities                |

## 14.2 Memory Management Strategy

Use:

- Stack allocation for short-lived objects.
- Value semantics for Card and other small domain objects.
- Unique ownership for exclusive object lifetimes.
- References for non-owning dependencies.
- Shared ownership only when justified.

Avoid unnecessary dynamic allocation.

Avoid raw owning pointers.

## 14.3 Lifetime Management

The lifetime of engine components must be at least as long as their required game session.

References and observers must not outlive the objects they reference.

Event subscriptions must be cleaned up when sessions or presentation components are destroyed.

---

# 15. Error Handling

The system should distinguish between:

- Invalid player actions.
- Invalid game configuration.
- Invalid game state.
- Insufficient chips.
- Insufficient cards.
- Internal engine errors.

Player input errors should be returned as structured action failures.

Failures are returned as `Result<T, E>` values (DECISIONS.md D-01). Exceptions are reserved for programmer errors and impossible states.

Unexpected internal errors must not silently leave partially updated game state.

Chip transfers and betting operations should be transactional at the logical operation level.

---

# 16. Implementation Priorities

The class implementation should follow this sequence.

### Stage 1: Domain

1. Suit and Rank.
2. Card.
3. Hand.
4. Deck.
5. Player.
6. Pot.
7. Domain value objects.

### Stage 2: Evaluation

1. HandEvaluationResult.
2. HandEvaluator.
3. HandComparator.

### Stage 3: Variant Rules

1. IGameRules.
2. TexasHoldemRules.
3. OmahaRules.
4. FiveCardDrawRules.

### Stage 4: Engine

1. GameState.
2. DealerManager.
3. CardDealer.
4. TurnManager.
5. BettingEngine.
6. PotManager.
7. GameEngine.

### Stage 5: Application

1. GameSession.
2. GameService.
3. PlayerActionService.

### Stage 6: Presentation

1. CLI.
2. GUI.

Each stage must include relevant unit tests before proceeding.

---

# 17. Class Design Acceptance Criteria

The class design is accepted when:

1. Every major class has a single defined responsibility.
2. All attributes have defined types.
3. Public and private responsibilities are identified.
4. Object ownership is documented.
5. Variant rules are independently replaceable.
6. Betting and hand evaluation are independent.
7. Presentation does not directly manipulate domain internals.
8. Private player information is protected.
9. Class relationships are documented.
10. Components can be independently unit tested.

---

# 18. Final Design Principle

Classes must represent meaningful domain concepts or independent application responsibilities.

Avoid creating classes merely to wrap one trivial operation.

The architecture should remain understandable to a developer learning C++, while still demonstrating professional software engineering practices.

The game engine should be modular enough to support new variants, AI players, different interfaces, and network multiplayer without fundamentally changing the domain model.

**End of CLASS_DESIGN.md**
