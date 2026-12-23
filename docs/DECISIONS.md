# DECISIONS.md

# Modular Poker Game Engine – C++

**Status:** Canonical decision log. All decisions below are **confirmed** unless marked otherwise.
**Rule:** When a decision changes, update this file first, then the affected documents (see AGENTS.md §2).

This file replaces the open-decision registers in the archived
`archive/SPECIFICATION_REVIEW.md` and `archive/IMPLEMENTATION_READINESS.md`.

---

## 1. Confirmed Decisions

| ID    | Decision                  | Resolution                                                                                                                                                                     | Canonical document                    |
| ----- | ------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------- |
| D-01  | C++ standard              | **C++20.** `std::expected` (C++23) is not used; the project defines its own `Result<T, E>` type.                                                                               | AGENTS §5, CLASS_DESIGN §15           |
| D-02  | MVP / first release       | **Texas Hold'em, No-Limit, CLI hot-seat, 2–9 players.** Omaha and Five-Card Draw follow as later milestones.                                                                    | DEVELOPMENT_ROADMAP §6                |
| D-03  | Variant betting defaults  | Hold'em: No-Limit. Omaha: Pot-Limit. Five-Card Draw: Fixed-Limit. Hold'em/Omaha may be configured with any structure; Draw supports Fixed-Limit only until further decision.    | GAME_RULES §6.1                       |
| D-04  | Short all-in reopening    | A raise below the minimum full raise does **not** reopen betting for players who already acted. Several short raises whose cumulative increase is ≥ one full raise **do** reopen it. | GAME_RULES §6.8                       |
| D-05  | Royal flush               | **Not a separate category.** It is an Ace-high Straight Flush. "Royal Flush" is a display name only.                                                                            | GAME_RULES §2, CLASS_DESIGN §3.9      |
| D-06  | Odd-chip distribution     | Per split pot, odd chips go one at a time to winners in clockwise order starting with the first winner to the left of the dealer button.                                       | GAME_RULES §8.7                       |
| D-07  | Session type              | **Freezeout.** Eliminated players do not return; the session ends when one player holds all chips. Moving button (the button always advances to the next *surviving* seat).   | GAME_RULES §7.5                       |
| D-08  | Draw deck exhaustion      | If the stock cannot satisfy all draws, the muck (discards) is shuffled and used for the remaining replacements. Burn and the stock are never mixed with live hands.            | GAME_RULES §5.4                       |
| D-09  | Showdown                  | MVP auto-reveals all remaining hands. Optional mucking is a future feature.                                                                                                     | GAME_RULES §9.1                       |
| D-10  | Hot-seat privacy          | Before private cards are shown, the CLI clears the screen and displays a "pass to Player X – press Enter" prompt. Only the acting player's cards are ever shown.               | GAME_DESIGN §10.1                     |
| D-11  | Fixed-limit raise cap     | Configurable; default 4 bets per round (1 bet + 3 raises). Cap does not apply heads-up by default (configurable).                                                               | GAME_RULES §6.1                       |
| D-12  | Draw replacement limit    | Default 3 cards, configurable (0–5). Zero allowed.                                                                                                                              | GAME_RULES §5.4                       |
| D-13  | Pot-limit formula         | Maximum *raise-to* = current bet + pot (all chips in the middle before the player acts) + amount to call. Worked example in GAME_RULES §6.1.                                                | GAME_RULES §6.1                       |
| D-14  | Randomness                | `IRandomProvider` (`nextBelow(bound)`) is passed to `Deck::shuffle`. `SeededRandomProvider` is the implementation (seeded for tests, `fromRandomDevice()` for play). Predetermined orders use `Deck::stacked(cards)`. Shuffle is an in-project Fisher–Yates over `std::mt19937_64` with in-project bounded sampling, so seeds are portable across standard libraries. | CLASS_DESIGN §11                      |
| D-15  | Architecture simplifications | Actions are a `std::variant`/value type (no command class per action). Game phases are an enum plus a transition table (no State-pattern classes). The engine **returns events**; there is no subscribe/notify observer. No `GameStateManager`; `GameController` is retired; its role is played by `GameService` in the application layer. | ARCHITECTURE §5, §7                   |
| D-16  | Chip accounting source of truth | Per-hand contributions live **only** in the engine's betting/pot ledger. `Player` holds stack, hand status and cards, and exposes no public mutators.                      | CLASS_DESIGN §2.4                     |
| D-17  | Heads-up and blinds       | Heads-up: button posts the small blind and acts first pre-flop, last post-flop. The big blind gets the option to raise when only called. A player short of a blind posts all they have (all-in). | GAME_RULES §7                         |

| D-18  | Raise amount semantics    | `Raise` carries `raiseTo`, the total bet level for the round, never the increment. `Bet` carries the bet size.                                                                  | CLASS_DESIGN §4.1                     |
| D-19  | Initial button seat       | The first button goes to `GameConfig::dealerStartingSeat` (default: first registered player), or the next playing seat. Later hands use the moving button (D-07).               | GAME_RULES §7.1                       |
| D-20  | Uncalled bets and pots    | An unmatched excess is returned to its owner and is not a pot. Pots are built from the contribution levels of players who have not folded; folded chips stay in the pots they reach. Players with no chips after settlement are Eliminated. | GAME_RULES §8.4–8.6                   |
| D-21  | Automatic progression     | The engine, not the caller, advances streets. When fewer than two players can still bet, the remaining streets are dealt at once with no betting round. `advancePhase()` is not part of the public API. | CLASS_DESIGN §5.1                     |
| D-22  | Variant rules extraction  | Done in Phase 9: `rules::IGameRules` with `CommunityCardRules` (Hold'em and Omaha, parameterised, not two subclasses) and `FiveCardDrawRules`. It answers only the variant questions (cards dealt, blinds or antes, what follows each betting round, fixed bet size, showdown card use); `VariantLayout` was removed. | CLASS_DESIGN §7                       |
| D-23  | Five-Card Draw defaults   | Adopted as configurable defaults (the former F-06 proposals): ante 5 and no blinds; Fixed-Limit with the small bet (10) before the draw and the big bet (20) after; the first active player left of the dealer acts first in both rounds and draws first. All-in players still draw. If fewer than two players can bet, the second round is skipped. The exchange is its own engine operation, `GameEngine::processDraw`, not a betting action. | GAME_RULES §5          |
| D-24  | GUI is a React web app    | The GUI is a React (Vite) single-page app in `interfaces/gui/`, served as static files, so a phone browser, a PWA or a Capacitor wrapper can reuse it later. It talks to a C++ HTTP/JSON adapter in `interfaces/web/` that owns the `GameEngine`; the engine stays authoritative and the client only submits actions (AGENTS.md §14). Each seat gets an unguessable token and the API returns only that seat's private cards. The client never implements poker rules; it renders `legalActions` from the server. Dependencies: nlohmann/json and cpp-httplib (header-only, fetched by CMake), React and Vite on the client. The server binds to localhost by default. | ARCHITECTURE §9.4 |
| D-25  | Web client updates        | Long polling replaces the 1.5 s poll: `GET /api/games/{id}?since=N&wait=S` is held until there is an event after `N`, for at most 25 s. Seat tokens stay in the header. At most 32 requests are held at once (later ones are answered immediately) and the server runs 64 threads. This is not the network protocol of F-02. | ARCHITECTURE §9.4 |
| D-26  | Hand history              | Kept in memory by the interfaces from the engine's events; lost when the program or server stops. The web API (`GET /api/games/{id}/history`) lists finished hands, with public events and only the requesting seat's cards. The CLI `history [N]` command shows public lines only, including the hand in progress. Persistence and replay are later features. | ARCHITECTURE §9 |
| D-27  | Saving web games          | Opt-in (`poker_web --save-dir DIR`). One JSON-lines file per game: settings, seed and seat tokens, then each accepted move. Restoring replays the moves through the engine (the shuffle is reproducible, D-14), so no deck or random state is serialised; hand history comes back with it. A replay that no longer matches (changed rules, damaged file) is reported and the file left untouched. A finished session's file is deleted. Files are owner-only. The CLI has no save. | ARCHITECTURE §9.4 |
| D-28  | Web shuffle seed          | The server alone chooses the seed of a web game. It is never returned to a client, and a `seed` in a create request is refused, because it reveals every card (AGENTS §14). `WebApi::Options::allowClientSeed` exists for tests only. The CLI keeps `--seed` (one shared device). This does not settle secure online randomness (F-03). | ARCHITECTURE §9.4 |

## 2. Deferred Decisions

| ID   | Decision                    | Blocking milestone  |
| ---- | --------------------------- | ------------------- |
| F-02 | Network protocol            | Network multiplayer |
| F-03 | Secure online randomness    | Network multiplayer |
| F-04 | Draw: maximum player count  | Five-Card Draw (reshuffle rule D-08 makes 9 players possible; revisit if playtesting disagrees) |
| F-05 | Optional mucking at showdown | Post-MVP           |
