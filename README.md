# Poker Game Engine

A modular, extensible, multi-variant poker game engine built with modern C++.

[![Language](https://img.shields.io/badge/Language-C%2B%2B20-blue.svg)](https://isocpp.org/)
[![Build](https://img.shields.io/badge/Build-CMake-green.svg)](https://cmake.org/)
[![Testing](https://img.shields.io/badge/Testing-GoogleTest-orange.svg)](https://google.github.io/googletest/)
[![Status](https://img.shields.io/badge/Status-Playable-brightgreen.svg)]()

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
| PostgreSQL (libpq), libsodium | Optional: user accounts and recorded results |
| nlohmann/json, cpp-httplib | Web API server (header-only, fetched by CMake) |
| React, Vite, Vitest        | Web client (`interfaces/gui`)      |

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
| 10    | GUI interface                | Web client (React) working, shared device or one phone per player; mobile packaging open |
| 11    | Advanced features and AI     | Started: hand history, saved web games, computer players that learn, user accounts |
| 12    | Network multiplayer          | Future  |

See [DEVELOPMENT_ROADMAP.md](docs/DEVELOPMENT_ROADMAP.md) for detailed acceptance criteria.

## 10. Build, Run and Play

This section is the complete guide, from a fresh checkout to playing. Everything runs on your own machine. The first configure and `npm install` need network access (they download GoogleTest, nlohmann/json, cpp-httplib and the React tooling).

### Quick start

With a C++20 compiler, CMake, Git and Node.js installed, run from the project folder:

```bash
cmake --preset debug && cmake --build --preset debug
(cd interfaces/gui && npm install && npm run build)
./build/debug/poker_web
```

Then open <http://127.0.0.1:8080>. The steps below explain each part and the optional features.

### Prerequisites

| Tool | Needed for | Notes |
| ---- | ---------- | ----- |
| A C++20 compiler | everything | Tested with Apple Clang 21, GCC 15, and the GCC/Clang on GitHub's `ubuntu-latest`. |
| CMake 3.21 or newer | build | Presets are used (`debug`, `release`). |
| Git | getting the code | |
| Node.js 18 or newer and npm | the web client only | CI uses Node 22. Not needed for the CLI or the C++ tests. |
| PostgreSQL, libpq and libsodium | user accounts only | Optional; see "Accounts and recorded results". |

### Step 1: Get the code

```bash
git clone https://github.com/rajan-lama/poker-game-cpp.git
cd poker-game-cpp
```

### Step 2: Build the C++ programs

```bash
cmake --preset debug
cmake --build --preset debug
```

This builds the engine, the terminal game `build/debug/poker_cli`, the web server `build/debug/poker_web`, and the tests. Use `--preset release` instead for an optimised build in `build/release/`.

### Step 3: Run the tests (recommended)

```bash
ctest --preset debug                      # the C++ tests (engine, CLI, web API)
cd interfaces/gui && npm install && npm test && cd ../..    # the React client's tests
```

Every test should pass. A failure is a bug: please report the test name and output.

### Step 4a: Play in the terminal

```bash
./build/debug/poker_cli                                   # 4 players, Texas Hold'em, No-Limit
./build/debug/poker_cli --names Ann,Bob,Cy --seed 42     # named players, reproducible shuffles
./build/debug/poker_cli --variant omaha --players 3      # Omaha (Pot-Limit by default)
./build/debug/poker_cli --variant draw --players 3       # Five-Card Draw (Fixed-Limit)
./build/debug/poker_cli --players 4 --bots 3             # you against three computer players
./build/debug/poker_cli --help                            # every option
```

It is hot-seat: before each turn the screen is cleared and the game asks you to pass the device to the next player. On your turn: `fold`, `check`, `call`, `bet N`, `raise N` (raise **to** N), `allin`, `help`, `quit` (short forms `f x c b r a ? q`). In Five-Card Draw the draw turn uses `draw 1 3` (exchange the cards at those positions) or `stand`. `history` shows this hand so far and `history 2` shows hand 2. Illegal moves are explained and you are asked again. The seed is printed at the start; run again with `--seed` to replay the same shuffles. `--no-clear` keeps the screen (for logs only; it gives up hot-seat privacy).

### Step 4b: Play in the browser

The browser game is a React app (`interfaces/gui`) served by `poker_web`, a C++ server that owns the engine and exposes it as a JSON API (DECISIONS.md D-24). The browser never applies poker rules; it shows the legal actions the server reports.

**1. Build the web client once** (and again after changing anything in `interfaces/gui`):

```bash
cd interfaces/gui
npm install
npm run build
npm run assets        # optional: copies the card artwork, see "Card artwork" below
cd ../..
```

**2. Start the server:**

```bash
./build/debug/poker_web
```

It prints `Poker server on http://127.0.0.1:8080`. Leave this terminal open; press `Ctrl+C` to stop the server.

**3. Open <http://127.0.0.1:8080> in a browser and choose how to play:**

- **One shared device.** Pick the game, the number of players and their names, keep "One shared device", and press **Deal**. After every move a "Pass the device to ..." screen hides the cards until the next player taps it.
- **Each player on their own phone.** Pick "Each player on their own phone" and press **Create game**. You get an **Invite players** list with one personal link per player. Send each player their link; it opens their seat, and the server only ever shows them their own cards. When everyone has joined, press **Deal first hand** on your screen. Screens update by themselves as soon as someone moves, and a phone's title shows "Your turn" when it is its player's move. For the links to work on other phones, see the next part.

**Playing on other phones (same Wi-Fi).** Phones cannot reach `127.0.0.1`, which always means "this device". Start the server so it listens on your network, and open it from your computer using its network address:

```bash
./build/debug/poker_web --host 0.0.0.0
ipconfig getifaddr en0        # macOS: prints your computer's address, for example 192.168.1.5
hostname -I                   # Linux: the same
```

Open `http://192.168.1.5:8080` (use your own address) in the browser on the computer, create the game there, and send the links. If a phone cannot connect, check that it is on the same Wi-Fi and that your firewall allows the port (change it with `--port 9000`). There is no login besides the per-seat links, so only do this on a network you trust, and keep the links private.

**Add to the home screen.** Open your seat link on the phone, then use the browser's "Add to Home Screen" to get an app icon. The app still needs the running server; there is no offline mode.

**Playing the computer.** Set "Computer players" on the start screen. They move as soon as it is their turn. They are simple opponents and see only their own cards.

**Accounts and recorded results.** With a PostgreSQL database the server asks players to register and log in, and records each hand they play. Install the database and the libraries first:

```bash
# macOS (Homebrew)
brew install postgresql@18 libpq libsodium
brew services start postgresql@18
export PATH="$(brew --prefix postgresql@18)/bin:$PATH"   # so that createdb is found

# Debian or Ubuntu
sudo apt install postgresql libpq-dev libsodium-dev
sudo systemctl start postgresql
sudo -u postgres createuser --createdb "$USER"             # once, so that you can create databases
```

Then build again. If CMake prints `libpq or libsodium not found: building without accounts`, a library is missing; after installing it, delete `build/debug` and build once more.

```bash
cmake --preset debug && cmake --build --preset debug
createdb poker_dev                                  # once; the server creates its tables
./build/debug/poker_web --db "dbname=poker_dev"
```

Use `POKER_DATABASE_URL` instead of `--db` if the connection string has a password. "My stats" shows your hands, wins and chips. **The server speaks plain HTTP:** on a shared network, others could read passwords as they are sent, so use a password you use nowhere else, or put the server behind an HTTPS proxy. Without `--db` there are no logins and nothing is recorded. To run the database tests, create an empty database and set `POKER_TEST_DB="dbname=poker_test"` for `ctest`.

**Training the computer.** The computer players can learn by playing against themselves. This takes a few minutes:

```bash
cmake --preset release && cmake --build --preset release
./build/release/poker_train                    # writes bot-policies/, prints how each does against the simple bot
./build/debug/poker_web --bot-policy bot-policies
./build/debug/poker_cli --players 3 --bots 2 --bot-policy bot-policies
```

**Resuming.** Reloading the page keeps your seat. By default a game lives in the server's memory, so stopping the server ends all games. Start it with `--save-dir poker-saves` to keep games across restarts. Those files contain every seat's link token and the shuffle seed (enough to work out all the cards), so do not share them.

**Card artwork.** `assets-bk/` holds the artwork supplied by the project owner (`game/cards-svg/` has the 52 card faces, `game/card_back.png`, `game/table.svg`, dealer and blind markers). `npm run assets` copies the cards into `interfaces/gui/public/cards`, and the next `npm run build` includes them. Without them the client draws plain CSS cards, so everything works either way. The artwork comes from the owner's `texas-2026` project, which is marked `UNLICENSED`, so `assets-bk/` and the copied cards are git-ignored until the redistribution rights are confirmed. No image in this project was generated.

**Developing the client** with live reload: run `./build/debug/poker_web` in one terminal and `cd interfaces/gui && npm run dev` in another, then open <http://localhost:5173> (it forwards `/api` to the server on port 8080).

### Troubleshooting

| Problem | Fix |
| ------- | --- |
| `poker_web` says "No built client" | Run `npm install && npm run build` in `interfaces/gui`, then start the server again. |
| `Could not listen on 127.0.0.1:8080` | Another program uses the port. Use `--port 9000` and open that port instead. |
| The page says it cannot reach the server | The server is not running. Start `./build/debug/poker_web`. |
| "This seat is not valid for the game any more" | The server was restarted without `--save-dir`, so the game is gone. Create a new game. |
| Other phones cannot open the link | See "Playing on other phones": use `--host 0.0.0.0` and your computer's network address, not `127.0.0.1`. |
| Cards look like plain text cards | Optional artwork is missing: `npm run assets`, then `npm run build`. |
| `npm install` prints "install-scripts ... blocked" | Expected and safe to ignore; the build and tests work without those scripts. |
| First `cmake --preset debug` fails to download | It needs network access for GoogleTest, nlohmann/json and cpp-httplib. |

### Continuous integration

`.github/workflows/ci.yml` builds and tests every push to `main` and every pull request: Linux (GCC and Clang, debug and release), macOS, an AddressSanitizer/UBSan build on Linux, and the React client (install, test, build). To run the same C++ checks locally:

```bash
cmake --preset release && cmake --build --preset release && ctest --preset release
cmake -S . -B build/asan -DPOKER_ENABLE_SANITIZERS=ON && cmake --build build/asan && ctest --test-dir build/asan
```

`.clang-format` and `.editorconfig` describe the code style (Allman braces, 4 spaces). Formatting is not enforced by CI.

## 11. Changelog

Newest first. There are no numbered releases yet, so entries are grouped by date. `D-NN` refers to [DECISIONS.md](docs/DECISIONS.md).

### 2026-12-23

**Added**

- Computer players in the terminal (`--bots N`) and the web client (D-29).
- Self-play training for the computer players with `poker_train`, used through `--bot-policy DIR` (D-30).
- User accounts: register, log in, log out, recorded hands and "My stats", stored in PostgreSQL through `--db` (D-31).
- Saving web games across server restarts with `--save-dir DIR` (D-27).
- Hand history in the web client and the CLI `history` command (D-26).
- Home-screen manifest and icons for phones.

**Changed**

- The web client now uses long polling, so other players' moves appear almost at once (D-25).
- CI runs the account database tests in the sanitizer job.

**Security**

- The web server alone chooses the shuffle seed and no longer sends it to browsers (D-28).

### 2026-12-22

**Added**

- Project documentation and specification.
- Engine: cards, deck, players, hand evaluation, game lifecycle, betting, main and side pots, showdown.
- Texas Hold'em, Omaha (Pot-Limit) and Five-Card Draw.
- Hot-seat command-line game.
- React web client and C++ JSON API, on one shared device or one phone per player (D-24).
- CI on Linux and macOS, and code formatting conventions.

## 12. Core Engineering Principles

### Correctness before features

Poker rules must be implemented and tested accurately before adding additional variants.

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

## 13. Current Project Status

Phases 0 to 9 are complete: Texas Hold'em, Omaha and Five-Card Draw are playable in the terminal, with automated tests. Phase 10 has a first version, the React web client.

Still open:

- Web client: offline support (needs HTTPS), Capacitor packaging, animations.
- Formatting is described in `.clang-format` but not enforced in CI.
- The rest of Phase 11 (replay, CLI save, stronger computer players, statistics) and network multiplayer (Phase 12).

## 14. Future Possibilities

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

## 15. Contributing and Development Workflow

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

## 16. License

License selection is pending.

A license should be selected before public distribution.

---

**Project principle:**

Build a correct, reusable poker engine first. Add interfaces, variants, AI, and networking as independent capabilities around that engine.
