# GAME_RULES.md

# Modular Poker Game Engine – C++

**Document Version:** 1.0  
**Status:** Initial Rule Specification  
**Supported Variants:** Texas Hold'em, Omaha, Five-Card Draw  
**Players:** 2–9  
**Betting Structures:** No-Limit, Pot-Limit, Fixed-Limit

---

# 1. General Poker Rules

## 1.1 Standard Deck

All initial poker variants use a standard 52-card deck.

The deck contains:

- Four suits.
- Thirteen ranks per suit.
- No jokers.

### Suits

1. Hearts.
2. Diamonds.
3. Clubs.
4. Spades.

### Card Rankings

Cards are ordered from highest to lowest:

Ace, King, Queen, Jack, Ten, Nine, Eight, Seven, Six, Five, Four, Three, Two.

Ace can also represent the lowest card in an Ace-to-Five straight.

## 1.2 Player Requirements

- Minimum players: 2.
- Maximum players: 9.
- Every player must have a unique identifier.
- Every active player must have sufficient chips to participate.
- A player may become all-in during a hand.
- Folded players cannot win the current hand.
- Eliminated players cannot participate in subsequent hands.

## 1.3 Game Terminology

| Term        | Meaning                                                |
| ----------- | ------------------------------------------------------ |
| Dealer      | Player assigned the dealer button                      |
| Small Blind | First mandatory blind contribution                     |
| Big Blind   | Second mandatory blind contribution                    |
| Ante        | Mandatory contribution before a hand                   |
| Pot         | Accumulated player contributions                       |
| Main Pot    | Primary pot available to eligible players              |
| Side Pot    | Additional pot created by unequal all-in contributions |
| Call        | Match the current amount required                      |
| Raise       | Increase the current betting amount                    |
| Fold        | Withdraw from the current hand                         |
| All-in      | Commit all remaining chips                             |
| Showdown    | Reveal and compare eligible hands                      |
| Kicker      | Additional card used to resolve equal combinations     |

---

# 2. Universal Hand Rankings

All three initial poker variants use the following standard hand rankings.

| Rank | Hand            | Description                       |
| ---: | --------------- | --------------------------------- |
|    9 | Straight Flush  | Five consecutive cards, same suit |
|    8 | Four of a Kind  | Four cards of equal rank          |
|    7 | Full House      | Three of a kind and one pair      |
|    6 | Flush           | Five cards of the same suit       |
|    5 | Straight        | Five consecutive cards            |
|    4 | Three of a Kind | Three cards of equal rank         |
|    3 | Two Pair        | Two separate pairs                |
|    2 | One Pair        | One pair                          |
|    1 | High Card       | No qualifying combination         |

A Royal Flush (A, K, Q, J, 10 of the same suit) is not a separate category. It is an Ace-high Straight Flush and uses "Royal Flush" only as a display name (DECISIONS.md D-05).

## 2.1 Tie-Breaking Rules

When two players have the same category, compare the relevant ranks.

### Straight Flush

Compare the highest card in the straight. An Ace-high straight flush is displayed as a Royal Flush; all royal flushes are equal.

### Four of a Kind

1. Compare the four matching cards.
2. Compare the kicker.

### Full House

1. Compare the three matching cards.
2. Compare the pair.

### Flush

Compare card ranks from highest to lowest.

### Straight

Compare the highest card in the straight.

### Three of a Kind

1. Compare the three matching cards.
2. Compare the highest remaining kicker.
3. Compare the second kicker.

### Two Pair

1. Compare the highest pair.
2. Compare the second pair.
3. Compare the kicker.

### One Pair

1. Compare the pair.
2. Compare the first kicker.
3. Compare the second kicker.
4. Compare the third kicker.

### High Card

Compare all five cards from highest to lowest.

## 2.2 Ace Handling

Ace has two possible roles:

- Highest card: above King.
- Lowest card: below Two when completing an Ace-low straight.

Valid Ace-low straight:

A, 2, 3, 4, 5.

Its straight-high value is Five.

Ace cannot wrap around to form an invalid straight such as:

Q, K, A, 2, 3.

## 2.3 Suit Tie-Breaking

Suits do not determine winners in standard poker.

Two players with identical five-card poker values must split the applicable pot.

---

# 3. Texas Hold'em Rules

## 3.1 Overview

Texas Hold'em uses:

- Two private cards per player.
- Five shared community cards.
- Four betting rounds.
- Best five-card hand from seven available cards.

Players may use:

- Both private cards.
- One private card.
- No private cards.

The best legal five-card combination determines the winner.

## 3.2 Initial Setup

1. Assign the dealer button.
2. Determine small blind position.
3. Determine big blind position.
4. Collect blinds.
5. Shuffle the deck.
6. Distribute two private cards to each player.

The first betting round begins after the private cards have been distributed.

## 3.3 Betting Round 1: Pre-Flop

The first action begins with the first active player to the left of the big blind.

Players can:

- Fold.
- Call.
- Raise.
- Go all-in.

The big blind is considered an existing bet.

If every player only calls, the big blind has the option to check or raise (the big blind option). A player who is all-in for less than the big blind does not reduce the amount others must call: the amount to call and the minimum raise increment remain the full big blind.

The betting round ends when:

- All remaining eligible players have matched the current required contribution.
- No further action is pending.
- Or only one player remains.

## 3.4 Betting Round 2: Flop

The dealer reveals three community cards.

The first eligible player to the left of the dealer begins the betting round.

Players can:

- Check.
- Bet.
- Call.
- Raise.
- Fold.
- Go all-in.

## 3.5 Betting Round 3: Turn

The dealer reveals one additional community card.

A fourth community card is now visible.

A new betting round begins.

## 3.6 Betting Round 4: River

The dealer reveals the fifth community card.

The final betting round begins.

## 3.7 Showdown

If two or more players remain after the final betting round:

1. Remaining players reveal their private cards.
2. The evaluator identifies the best five-card hand.
3. The comparator ranks the hands.
4. The pot manager determines eligible winners.
5. The pot is distributed.

If all players except one fold before showdown, the remaining player wins without needing to reveal private cards.

---

# 4. Omaha Poker Rules

## 4.1 Overview

Omaha follows the general Texas Hold'em structure but uses different card-selection rules.

Each player receives four private cards.

Five community cards are shared.

A valid final hand must contain:

- Exactly two private cards.
- Exactly three community cards.

This restriction is mandatory.

## 4.2 Initial Setup

1. Assign dealer button.
2. Determine blinds.
3. Collect blinds.
4. Shuffle deck.
5. Distribute four private cards to every player.

## 4.3 Betting Structure

The initial preferred configuration is Pot-Limit Omaha.

Players can:

- Fold.
- Check.
- Call.
- Bet.
- Raise.
- Go all-in.

## 4.4 Community Card Distribution

| Phase | Community cards |
| ----- | --------------: |
| Flop  |               3 |
| Turn  |               1 |
| River |               1 |
| Total |               5 |

Betting occurs after each distribution phase.

## 4.5 Hand Evaluation

The evaluator must generate valid combinations using exactly:

- Two of the player's four private cards.
- Three of the five community cards.

It must not evaluate arbitrary combinations of five cards from all nine available cards.

The strongest valid combination determines the winner.

## 4.6 Pot-Limit Rules

The maximum legal raise is constrained by the current pot size.

The engine must calculate the maximum raise based on:

- Current pot.
- Amount required to call.
- Existing betting amount.
- Player's remaining chips.

The maximum legal wager cannot exceed the player's available chips.

---

# 5. Five-Card Draw Rules

## 5.1 Overview

Five-Card Draw is a closed-hand poker variant.

Each player receives five private cards.

There are no community cards.

Players can exchange selected cards to improve their hands.

## 5.2 Initial Setup

1. Assign dealer button.
2. Collect antes (Five-Card Draw defaults to antes, not blinds).
3. Shuffle the deck.
4. Distribute five private cards to every player.

## 5.3 First Betting Round

Proposed defaults, pending confirmation (DECISIONS.md F-06): Fixed-Limit, an ante from every player, the first active player to the left of the dealer acts first in both betting rounds, the first round uses the small bet and the second round uses the big bet.

Players inspect their private cards.

Depending on the configured betting structure, they can:

- Check.
- Bet.
- Call.
- Raise.
- Fold.
- Go all-in.

## 5.4 Draw Phase

Players who remain eligible may discard and replace cards, one player at a time starting to the left of the dealer.

Default configuration (DECISIONS.md D-12):

- Maximum three cards replaced per player (configurable, 0–5).
- Players may choose to keep all five cards.
- Discarded cards go to the muck.
- Replacement cards come from the undealt stock.

Stock exhaustion (DECISIONS.md D-08): with many players the stock can run out. For example, nine players hold 45 cards and leave only 7 in the stock. If the stock cannot satisfy a requested replacement, the muck is shuffled with the injected random provider and used for the remaining replacements. Cards in live hands are never part of that reshuffle, so no duplicate card can exist.

The discard limit should be configurable.

## 5.5 Second Betting Round

After all eligible players complete their draw actions, the second betting round begins.

Players can perform legal betting actions according to the configured betting structure.

## 5.6 Showdown

Remaining players reveal their final five-card hands.

The evaluator determines hand strength.

The pot manager distributes the pot to the winner or winners.

---

# 6. Betting Rules

## 6.1 Betting Structures

The engine must support three betting structures.

Variant defaults (DECISIONS.md D-03): Texas Hold'em uses No-Limit, Omaha uses Pot-Limit, and Five-Card Draw uses Fixed-Limit. Hold'em and Omaha may be configured with any of the three structures. Five-Card Draw supports Fixed-Limit only. An unsupported combination is rejected during configuration validation, before a hand starts.

### No-Limit

Players may bet or raise any legal amount up to their available chips, subject to minimum-raise requirements.

### Pot-Limit

The maximum legal bet or raise is restricted by the current pot.

**Formula (DECISIONS.md D-13):** maximum raise-to = current bet + pot + amount to call, where *pot* is every chip in the middle before the player acts (including blinds and earlier rounds).

Example: pot 100, current bet 20, player has nothing committed this round.

| Item                                  | Chips |
| ------------------------------------- | ----: |
| Amount to call                        |    20 |
| Pot after the hypothetical call       |   120 |
| Maximum raise increment               |   120 |
| Maximum raise-to (new bet level)      |   140 |
| Additional chips from this player     |   140 |

The raise increment, the amount to call, the total contribution, and the new bet level are distinct values and must not be mixed. The player's stack and the minimum-raise rule still apply.

### Fixed-Limit

Betting amounts follow predefined limits.

The configuration must define:

- Small bet.
- Big bet.
- Minimum opening bet.
- Raise increment.
- Maximum number of bets and raises per round (default 4: one bet and three raises; not applied heads-up unless configured; DECISIONS.md D-11).

## 6.2 Check

A player may check when no additional contribution is required to remain in the hand.

Checking does not increase the pot.

## 6.3 Call

A player calls by contributing the amount required to match the current betting amount.

If the player cannot afford the full amount, they may call all-in for their remaining chips.

## 6.4 Bet

A bet is an opening wager in a betting round where no wager is currently outstanding.

The amount must comply with the selected betting structure.

## 6.5 Raise

A raise increases the current betting amount.

The engine must validate:

- Minimum raise size.
- Maximum raise size.
- Player chip balance.
- Whether betting is currently open to that player.

## 6.6 Fold

A folded player:

- Cannot take further actions in the current hand.
- Cannot win any pot.
- Retains their remaining chip balance.
- Cannot recover previously committed contributions.

## 6.7 All-In

A player goes all-in by committing their remaining chips.

An all-in player:

- Cannot perform further betting actions.
- Remains eligible for pots they have contributed to.
- May win a main pot or applicable side pot.
- Cannot win contributions from players in pots for which they are ineligible.

## 6.8 Minimum Raise and Reopening

For No-Limit and Pot-Limit betting:

- The minimum raise increment is the size of the previous full bet or raise. The opening minimum is the big blind (or the configured minimum bet).
- The engine must track the current bet level, the last full raise increment, and which players still owe action.
- A **full raise** increases the bet level by at least the minimum raise increment. It sets a new minimum increment and reopens betting for all players.
- A **short all-in** raise increases the bet level by less than the minimum increment. It does not change the minimum raise increment.

Reopening model (DECISIONS.md D-04):

- A short all-in does not reopen betting for players who have already acted since the last full raise. They may only fold or call.
- Players who have not yet acted facing the short all-in keep all options.
- If several short all-ins cumulatively raise the bet level by at least one full raise increment since a player's last action, betting is reopened for that player.

The amount to call, the raise increment, the player's total contribution, and the resulting bet level are distinct values and must not be mixed.

## 6.9 Betting Round Completion

A betting round completes when:

- All remaining players who can act have acted.
- All required contributions are matched.
- No player has a pending response to a wager or raise.

All-in players do not need to act again.

Folded players are excluded.

If only one player remains, the hand ends immediately.

If all remaining players are all-in, remaining community cards are dealt without additional betting.

---

# 7. Dealer and Blind Management

## 7.1 Dealer Button

The dealer button identifies the nominal dealer position.

It rotates clockwise to the next surviving seat after each completed hand (moving button, DECISIONS.md D-07).

## 7.2 Heads-Up Rules

When only two players participate:

- The dealer button is also the small blind.
- The other player is the big blind.
- The dealer acts first before the flop.
- The dealer acts last after the flop.

## 7.3 Three or More Players

For games with three or more players:

- Small blind is immediately left of the dealer.
- Big blind is immediately left of the small blind.
- Pre-flop action begins left of the big blind.
- Post-flop action begins with the first eligible player left of the dealer.

## 7.4 Blind Amounts

Blind amounts must be configurable.

The engine must validate that a blind contribution does not exceed the player's available chips.

A short blind is considered an all-in contribution.

## 7.5 Player Elimination and Blind Rotation

The engine must handle:

- Players leaving between hands.
- Joining after the session starts is post-MVP under the freezeout model.
- Players becoming eliminated.
- Changes in dealer position.
- Changes in blind positions.

A player cannot join or leave in the middle of an active hand through ordinary session-management operations.

Session type (DECISIONS.md D-07): freezeout. Eliminated players do not return, and the session ends when one player holds all the chips.

---

# 8. Pot and Side-Pot Rules

## 8.1 Contribution Tracking

The engine must maintain each player's total contribution to the current hand.

Only chips actually committed to the pot count as contributions.

## 8.2 Main Pot

The main pot contains contributions up to the lowest applicable contribution level among participating players.

## 8.3 Side Pot

When players commit different amounts because of all-in situations, additional pots may be created.

Each pot must have its own eligibility list.

## 8.4 Example

Consider three players:

| Player   | Contribution |
| -------- | -----------: |
| Player A |          100 |
| Player B |          200 |
| Player C |          300 |

Total contributions: 600 chips.

The pots are:

| Pot        | Calculation | Amount | Eligible players |
| ---------- | ----------- | -----: | ---------------- |
| Main       | 100 × 3     |    300 | A, B, C          |
| Side Pot 1 | 100 × 2     |    200 | B, C             |
| Uncalled   | 300 − 200   |    100 | returned to C    |

C's last 100 chips were matched by nobody, so they are returned to C and do not form a pot (§8.6). C's result is the same as if C had won that amount.

Each pot is evaluated independently.

If Player A has the strongest hand, Player A can win only the main pot.

Player B can win the main pot and the side pot.

Player C can win both pots, and always gets the 100 back.

## 8.5 Folded Contributions

A player who folds remains a contributor to the pot.

However, that player is removed from all winner eligibility lists.

## 8.6 Uncalled Bets

Any unmatched excess contribution must be returned to the player who made it.

It must not be incorrectly awarded as winnings.

## 8.7 Split Pots

If multiple eligible players tie:

- Divide the applicable pot equally.
- Handle indivisible remainder chips deterministically.
- Apply the split independently to each pot.

The remainder distribution rule must be consistent and documented. Odd chips are awarded one at a time, clockwise, starting with the first tied winner to the left of the dealer button, independently for each split pot (DECISIONS.md D-06).

---

# 9. Showdown Rules

## 9.1 Showdown Eligibility

Only players who have not folded may participate in showdown.

The MVP automatically reveals all remaining hands (DECISIONS.md D-09). Optional mucking is a future feature.

All-in players remain eligible.

## 9.2 Hand Comparison

The evaluator must return a comparable hand-strength result.

The comparator must consider:

1. Hand category.
2. Combination rank.
3. Secondary rank.
4. Kicker values.

## 9.3 Multiple Winners

If multiple players have equal best hands:

- Mark all tied players as winners.
- Divide the applicable pot.
- Process main and side pots independently.

## 9.4 Automatic Winner

If every other player folds:

- The last remaining player wins the hand.
- No showdown is required.
- Private cards do not need to be revealed.

---

# 10. Card Distribution Rules

## 10.1 Distribution Integrity

The deck must guarantee:

- No duplicate card distribution.
- No distribution of unavailable cards.
- Correct number of cards for each variant.
- Proper handling of burn cards where required.

## 10.2 Burn Cards

Texas Hold'em and Omaha should follow conventional dealing procedures:

- Burn one card before the flop.
- Burn one card before the turn.
- Burn one card before the river.

Five-Card Draw does not require community-card burn procedures.

Burned cards must never be exposed through player-facing interfaces.

## 10.3 Insufficient Deck Cards

If insufficient cards remain for a valid game operation, the engine must detect the condition.

The engine must not silently create duplicate cards.

The game should only proceed with a documented valid recovery procedure or reject the invalid operation.

---

# 11. Game Configuration

The game must support configurable settings.

### 11.1 General Settings

- Poker variant.
- Minimum players.
- Maximum players.
- Initial chip balance.
- Currency or chip display label.
- Dealer starting position.
- Random seed configuration for testing.

### 11.2 Betting Settings

- Betting structure.
- Small blind.
- Big blind.
- Ante.
- Minimum bet.
- Fixed-limit amounts.
- Maximum raise count where applicable.

### 11.3 Variant Settings

- Private cards per player.
- Draw limits.
- Community-card distribution.
- Betting phases.
- Evaluation-selection rules.

Configuration must be validated before a game starts.

---

# 12. Game Invariants

The following conditions must always hold.

1. A standard deck contains 52 unique cards.
2. No card can be dealt twice in the same hand.
3. A player cannot spend more chips than they possess.
4. A folded player cannot win a pot.
5. An all-in player cannot take additional betting actions.
6. Every pot has an explicit eligibility list.
7. Side pots must be evaluated independently.
8. Total chips must be conserved during hand settlement.
9. Omaha hands must use exactly two private and three community cards.
10. Texas Hold'em hands must use the best legal five-card combination.
11. Five-Card Draw must not use community cards.
12. A betting round cannot finish while an eligible player still has an outstanding response.
13. A completed hand must not contain unresolved contributions.
14. Suit ranking must not determine standard poker winners.

---

# 13. Edge Cases

The engine must explicitly test the following situations.

| Scenario                          | Expected behavior                            |
| --------------------------------- | -------------------------------------------- |
| All players except one fold       | Remaining player wins                        |
| Two players have identical hands  | Split applicable pot                         |
| Player goes all-in                | Player remains eligible                      |
| Multiple players go all-in        | Calculate multiple side pots                 |
| Player cannot match a bet         | Player may call all-in                       |
| Player attempts invalid raise     | Reject action                                |
| Player has no chips               | Cannot enter next hand                       |
| Player has fewer chips than blind | Post available chips and become all-in       |
| All remaining players are all-in  | Deal remaining cards and proceed to showdown |
| Uncalled excess bet               | Return excess                                |
| Omaha invalid card selection      | Reject evaluation                            |
| Ace-low straight                  | Recognize as valid straight                  |
| Equal flushes                     | Compare card ranks                           |
| Duplicate card detected           | Reject invalid state                         |
| Insufficient deck                 | Prevent invalid distribution                 |
| Heads-up play                     | Apply heads-up dealer and blind rules        |

---

# 14. Rule Validation and Testing

Every rule must have test cases.

### Hand Evaluation

- Straight Flush (including Ace-high, displayed as Royal Flush).
- Four of a Kind.
- Full House.
- Flush.
- Straight.
- Three of a Kind.
- Two Pair.
- One Pair.
- High Card.

### Betting

- Check.
- Call.
- Bet.
- Raise.
- Fold.
- All-in.
- Short all-in.
- Minimum raise.
- Betting reopening.

### Pot Management

- Main pot.
- Single side pot.
- Multiple side pots.
- Folded contributions.
- Uncalled bets.
- Split pots.
- Odd-chip distribution.

### Variants

- Texas Hold'em card selection.
- Omaha exact two-plus-three selection.
- Five-Card Draw replacement.
- Variant-specific betting phases.

---

# 15. Rule Specification Governance

This document is the authoritative reference for poker rules implemented by the engine.

When a rule changes:

1. Update this document.
2. Update the relevant architecture or class specification if necessary.
3. Add or update tests.
4. Implement the change.
5. Verify existing variant behavior.

Rules must not be changed silently inside implementation code.

---

# 16. Final Rule Design Principle

The engine must distinguish between:

- General poker rules.
- Variant-specific rules.
- Betting-structure rules.
- Game-state rules.
- Pot-settlement rules.

The same card system, player system, and hand-ranking system should be reused across supported variants wherever the rules permit.

Each variant must retain its own specific dealing, betting, and evaluation-selection behavior.

**Correct poker behavior takes priority over implementation convenience.**

---

**End of GAME_RULES.md**
