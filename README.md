# Poker Game Engine

A modular, extensible, multi-variant poker game engine built with modern C++.

[![Language](https://img.shields.io/badge/Language-C%2B%2B20-blue.svg)](https://isocpp.org/)
[![Build](https://img.shields.io/badge/Build-CMake-green.svg)](https://cmake.org/)
[![Testing](https://img.shields.io/badge/Testing-GoogleTest-orange.svg)](https://google.github.io/googletest/)
[![Status](https://img.shields.io/badge/Status-Documentation%20Phase-yellow.svg)]()

## 1. Overview

Poker Game Engine is an experimental software engineering project designed to build a reusable, extensible poker engine using modern C++.

The project supports multiple poker variants through a shared game engine rather than implementing each game independently.

It is intended to serve two purposes:

1. **Learning:** Explore C++, object-oriented programming, software architecture, algorithms, data structures, and software testing through a practical project.
2. **Engineering:** Build a maintainable, testable, and extensible poker engine that can eventually support desktop interfaces, AI players, simulations, and network multiplayer.

The engine will initially focus on three poker variants:

- Texas Hold'em.
- Omaha.
- Five-Card Draw.

The project will begin with a command-line interface and later introduce a graphical interface.

## 2. Project Objectives

### Learning objectives

- Apply modern C++ programming principles.
- Understand object-oriented design.
- Practice encapsulation, abstraction, and polymorphism.
- Apply design patterns where appropriate.
- Understand memory ownership and resource management.
- Implement game-related algorithms.
- Write automated unit and integration tests.
- Use CMake for project organization and builds.
- Practice professional software development workflows.

### Engineering objectives

- Build one reusable poker engine.
- Support multiple poker variants.
- Separate game rules from presentation.
- Implement accurate betting and pot calculations.
- Support different betting structures.
- Provide deterministic testing and reproducible simulations.
- Prepare the architecture for future network multiplayer.
- Maintain a clear and comprehensive technical specification.

## 3. Supported Game Variants

### Texas Hold'em

<details>
<summary>Initial configuration</summary>

- Two private cards per player.
- Five community cards.
- Pre-flop, flop, turn, and river.
- Best five-card hand wins.
- Initial betting structure: No-Limit.

</details>

### Omaha

<details>
<summary>Initial configuration</summary>

- Four private cards per player.
- Five community cards.
- Players must use exactly two private cards and three community cards.
- Initial betting structure: Pot-Limit Omaha.

</details>

### Five-Card Draw

<details>
<summary>Initial configuration</summary>

- Five private cards per player.
- A draw phase.
- Players can exchange cards.
- Initial replacement limit: Three cards.
- Initial betting structure: Fixed-Limit.

</details>

These are the default configurations. Betting structures and draw restrictions remain configurable where the variant supports alternatives.

**Release order (docs/DECISIONS.md D-02):** the first release is Texas Hold'em (No-Limit) in the CLI with hot-seat multiplayer. Omaha and Five-Card Draw follow on the same engine.

## 4. Project Scope

| Feature         | Initial target          | Future target                |
| --------------- | ----------------------- | ---------------------------- |
| Game variants   | Three variants          | Additional variants          |
| Players         | 2–9                     | Configurable                 |
| Interface       | CLI                     | GUI                          |
| Multiplayer     | Local                   | Network                      |
| Betting         | Core structures         | Expanded rule configurations |
| Hand evaluation | Standard poker rankings | Additional formats           |
| AI opponents    | Not initially           | Yes                          |
| Simulation      | Basic testing           | Advanced simulations         |
| Game history    | Basic                   | Replay and statistics        |

## 5. Architecture

The project follows a layered, modular architecture.

```text
                 +-------------------------+
                 |      User Interface     |
                 |                         |
                 |       CLI / GUI         |
                 +------------+------------+
                              |
                 +------------v------------+
                 |    Application Layer    |
                 |                         |
                 | GameService             |
                 | GameSession             |
                 | PlayerActionService     |
                 +------------+------------+
                              |
                 +------------v------------+
                 |       Game Engine       |
                 |                         |
                 | GameEngine              |
                 | GameState               |
                 | BettingEngine           |
                 | PotManager              |
                 | TurnManager             |
                 +------------+------------+
                              |
                 +------------v------------+
                 |      Variant Rules      |
                 |                         |
                 | TexasHoldemRules        |
                 | OmahaRules              |
                 | FiveCardDrawRules       |
                 +------------+------------+
                              |
                 +------------v------------+
                 |       Domain Layer      |
                 |                         |
                 | Card                    |
                 | Deck                    |
                 | Hand                    |
                 | Player                  |
                 | Pot                     |
                 +------------+------------+
                              |
                 +------------v------------+
                 |     Hand Evaluation     |
                 |                         |
                 | HandEvaluator           |
                 | HandComparator          |
                 +-------------------------+
```

### Architectural principles

- Separation of concerns.
- Composition over inheritance.
- Encapsulation of game state.
- Dependency injection where useful.
- Interface-based abstraction for interchangeable components.
- Independent game rules.
- Reusable domain models.
- Testable business logic.

The game engine must not depend on CLI or GUI implementations.

## 6. Technology Stack

| Technology                 | Purpose                            |
| -------------------------- | ---------------------------------- |
| C++20                      | Primary programming language       |
| CMake                      | Build system                       |
| STL                        | Core data structures and utilities |
| GoogleTest                 | Unit and integration testing       |
| CTest                      | Test execution                     |
| Git                        | Version control                    |
| GitHub Actions             | Continuous integration             |
| AddressSanitizer           | Memory error detection             |
| UndefinedBehaviorSanitizer | Undefined behavior detection       |
| Static analysis tools      | Code quality                       |

C++20 is the confirmed standard (DECISIONS.md D-01).

## 7. Repository Structure

Proposed repository structure:

```text
poker-game/
│
├── README.md
├── AGENTS.md
├── CMakeLists.txt
├── .gitignore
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
```

This structure is a design target. Directories and implementation files will be introduced progressively as development begins.

## 8. Documentation

The documentation is the source of truth for the design and development process.

| Document                                                | Description                                    |
| ------------------------------------------------------- | ---------------------------------------------- |
| [GAME_DESIGN.md](docs/GAME_DESIGN.md)                   | Product vision and game design                 |
| [ARCHITECTURE.md](docs/ARCHITECTURE.md)                 | System architecture and layers                 |
| [GAME_RULES.md](docs/GAME_RULES.md)                     | Poker rules and betting mechanics              |
| [CLASS_DESIGN.md](docs/CLASS_DESIGN.md)                 | Classes, responsibilities, and relationships   |
| [TESTING_STRATEGY.md](docs/TESTING_STRATEGY.md)         | Testing approach and acceptance criteria       |
| [DEVELOPMENT_ROADMAP.md](docs/DEVELOPMENT_ROADMAP.md)   | Development phases and milestones              |
| [AGENTS.md](AGENTS.md)                                  | Instructions for developers and coding agents  |
| [DECISIONS.md](docs/DECISIONS.md)                       | Confirmed and deferred decisions               |

## 9. Development Roadmap

Development will proceed incrementally.

| Phase | Milestone                    | Status  |
| ----- | ---------------------------- | ------- |
| 0     | Project foundation           | Complete |
| 1     | Domain layer                 | Complete |
| 2     | Hand evaluation              | Complete |
| 3     | Game state and orchestration | Complete |
| 4     | Betting engine               | Complete |
| 5     | Pot management               | Complete |
| 6     | Texas Hold'em                | Complete (rules extraction moved to Phase 9) |
| 7     | CLI interface                | Complete |
| 8     | Omaha                        | Complete |
| 9     | Five-Card Draw               | Complete |
| 10    | GUI interface                | Web client (React) working; mobile packaging open |
| 11    | Advanced features and AI     | Future  |
| 12    | Network multiplayer          | Future  |

See [DEVELOPMENT_ROADMAP.md](docs/DEVELOPMENT_ROADMAP.md) for detailed acceptance criteria.

## 10. Build and Development

The CMake foundation exists: core library, CLI stub, and a GoogleTest smoke test. GoogleTest is downloaded at configure time, so the first configure needs network access.

### Prerequisites

- A C++20-compatible compiler.
- CMake.
- Git.
- GoogleTest for testing.

### Configure

```bash
cmake --preset debug
```

### Build

```bash
cmake --build --preset debug
```

### Run tests

```bash
ctest --preset debug
```

### Continuous integration

`.github/workflows/ci.yml` builds and tests every push to `main` and every pull request on Linux (GCC and Clang, debug and release), macOS, and an AddressSanitizer/UBSan build on Linux. To run the same checks locally:

```bash
cmake --preset release && cmake --build --preset release && ctest --preset release
cmake -S . -B build/asan -DPOKER_ENABLE_SANITIZERS=ON && cmake --build build/asan && ctest --test-dir build/asan
```

`.clang-format` and `.editorconfig` describe the code style (Allman braces, 4 spaces). Formatting is not enforced by CI.

### Run the CLI

The CLI target is `poker_cli` (built to `build/debug/poker_cli`). It plays hot-seat poker for 2 to 9 players on one machine:

```bash
./build/debug/poker_cli                                   # 4 players, Texas Hold'em, No-Limit
./build/debug/poker_cli --names Ann,Bob,Cy --seed 42     # named players, reproducible shuffles
./build/debug/poker_cli --variant omaha --structure potlimit --players 3
./build/debug/poker_cli --help                            # every option
```

Before each turn the screen is cleared and the game asks you to pass the device to the next player, so nobody sees another player's cards. On your turn the screen shows the table, your cards, and what you may do. Commands: `fold`, `check`, `call`, `bet N`, `raise N` (raise **to** N), `allin`, `help`, `quit` (short forms: `f x c b r a ? q`). In Five-Card Draw (`--variant draw`) the draw turn uses `draw 1 3` (exchange the cards at those positions) or `stand`. Illegal moves are explained and you are asked again. The seed is printed at the start; run again with `--seed` to replay the same shuffles.

## 11. Core Engineering Principles

### Correctness before features

Poker rules must be implemented and tested accurately before adding additional variants.

### Run the web client

The web client is a React app (`interfaces/gui`, built with Vite) that talks to `poker_web`, a C++ server that owns the engine and exposes it as a JSON API (DECISIONS.md D-24). The browser never applies poker rules; it shows the legal actions the server reports.

```bash
cmake --preset debug && cmake --build --preset debug      # builds poker_web (fetches nlohmann/json and cpp-httplib)
cd interfaces/gui && npm install && npm run build         # builds the React client into interfaces/gui/dist
npm run assets                                            # optional: copy card artwork from assets-bk (see below)
cd ../.. && ./build/debug/poker_web                       # then open http://127.0.0.1:8080
```

Hot-seat works as in the CLI: after every move a "pass the device" screen hides the cards until the next player taps it. For development run `./build/debug/poker_web` and `npm run dev` (port 5173, proxies `/api` to the server). The server listens on `127.0.0.1` only; `--host 0.0.0.0` exposes it to your network (there is no login beyond the per-seat tokens, so use it on trusted networks). The client has unit tests (`npm test`).

Each seat receives an unguessable token when the game is created, and every API call carries it, so the server returns only that seat's private cards. This is the groundwork for one phone per player. A mobile app can wrap the same client (PWA or Capacitor) later.

### Image assets

`assets-bk/` holds the artwork for the future GUI (`game/cards-svg/` has the 52 card faces, `game/card_back.png`, `game/table.svg`, dealer and blind markers). The text CLI does not use it; the web client uses it through `npm run assets` (copies it to `interfaces/gui/public/cards`, also git-ignored) and falls back to CSS-drawn cards without it. It was supplied by the project owner from their `texas-2026` project, which is marked `UNLICENSED`, so the folder is git-ignored until the redistribution rights are confirmed. No image in this project was generated.

### One engine, multiple variants

Different variants should reuse the same core engine through explicit rules and configurations.

### Interface independence

CLI and GUI must use the same application and game-engine functionality.

### Testability

Important components must be independently testable.

### Reproducibility

Randomized game scenarios must be reproducible through controlled card sequences and recorded seeds.

### Maintainability

Prefer clear responsibilities and simple abstractions over unnecessary complexity.

### Security and privacy

Private cards, player actions, and game state must be exposed only to the appropriate participants. Future network multiplayer will require additional security controls.

## 12. Current Project Status

<details>
<summary>Documentation phase</summary>

The project currently has a documented design covering:

- Product requirements.
- Game rules.
- Architecture.
- Class responsibilities.
- Testing strategy.
- Development roadmap.
- Coding-agent guidelines.
- Confirmed decision log (DECISIONS.md).

No C++ implementation is claimed to be complete.

The next milestone is Phase 1: Card, Deck, `Result`, and the injectable random provider, with tests.

</details>

## 13. Future Possibilities

Once the core engine is stable, the architecture may support:

- AI poker opponents.
- Human-versus-AI games.
- Automated poker simulations.
- Hand-history recording.
- Game replay.
- Player statistics.
- Multiple table management.
- Network multiplayer.
- Tournament mode.
- Additional poker variants.
- GUI animations and card interactions.

These are future possibilities, not requirements for the initial MVP.

## 14. Contributing and Development Workflow

Before implementing a feature:

1. Read the relevant design documents.
2. Understand the existing architecture.
3. Identify the affected components.
4. Define expected behavior.
5. Add or update tests.
6. Implement the smallest complete change.
7. Run the test suite.
8. Update documentation where necessary.

All contributions should follow `AGENTS.md`.

## 15. License

License selection is pending.

A license should be selected before public distribution.

---

**Project principle:**

Build a correct, reusable poker engine first. Add interfaces, variants, AI, and networking as independent capabilities around that engine.
