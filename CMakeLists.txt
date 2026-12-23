
cmake_minimum_required(VERSION 3.21)

project(PokerGameEngine
    VERSION 0.1.0
    DESCRIPTION "A modular multi-variant poker game engine"
    LANGUAGES CXX
)

# --------------------------------------------------
# C++ configuration
# --------------------------------------------------

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --------------------------------------------------
# Build options
# --------------------------------------------------

option(POKER_BUILD_TESTS "Build unit tests" ON)
option(POKER_ENABLE_WARNINGS "Enable compiler warnings" ON)
option(POKER_ENABLE_SANITIZERS "Enable address and undefined behavior sanitizers" OFF)

# --------------------------------------------------
# Compiler warnings
# --------------------------------------------------

function(poker_enable_warnings target)
    if(NOT POKER_ENABLE_WARNINGS)
        return()
    endif()

    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4
            /permissive-
        )
    else()
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wshadow
        )
    endif()
endfunction()

# --------------------------------------------------
# Sanitizers
# --------------------------------------------------

function(poker_enable_sanitizers target)
    if(NOT POKER_ENABLE_SANITIZERS)
        return()
    endif()

    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
        )

        target_link_options(${target} PRIVATE
            -fsanitize=address,undefined
        )
    elseif(MSVC)
        message(WARNING
            "POKER_ENABLE_SANITIZERS is not configured for MSVC."
        )
    endif()
endfunction()

# --------------------------------------------------
# Core library
# --------------------------------------------------

add_library(poker_core
    src/application/BotPlayer.cpp
    src/application/BotPolicy.cpp
    src/application/BotPolicyFiles.cpp
    src/application/BotTrainer.cpp
    src/common/SeededRandomProvider.cpp
    src/domain/Card.cpp
    src/domain/ChipAmount.cpp
    src/domain/Deck.cpp
    src/domain/GameConfig.cpp
    src/domain/Hand.cpp
    src/domain/Player.cpp
    src/engine/BettingEngine.cpp
    src/engine/CardDealer.cpp
    src/engine/PotManager.cpp
    src/engine/DealerManager.cpp
    src/engine/GameEngine.cpp
    src/engine/PhaseTransitions.cpp
    src/engine/SeatOrder.cpp
    src/engine/TurnManager.cpp
    src/evaluation/HandComparator.cpp
    src/evaluation/ShowdownEvaluator.cpp
    src/rules/GameRules.cpp
    src/evaluation/HandEvaluationResult.cpp
    src/evaluation/HandEvaluator.cpp
)

add_library(Poker::Core ALIAS poker_core)

target_include_directories(poker_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

poker_enable_warnings(poker_core)
poker_enable_sanitizers(poker_core)

# --------------------------------------------------
# CLI executable
# --------------------------------------------------

add_library(poker_cli_lib STATIC
    interfaces/cli/ActionParser.cpp
    interfaces/cli/CliApplication.cpp
    interfaces/cli/CliOptions.cpp
    interfaces/cli/CliRenderer.cpp
    interfaces/cli/StdinPlayerInput.cpp
)

target_include_directories(poker_cli_lib PUBLIC interfaces/cli)
target_link_libraries(poker_cli_lib PUBLIC Poker::Core)

poker_enable_warnings(poker_cli_lib)
poker_enable_sanitizers(poker_cli_lib)

add_executable(poker_train interfaces/train/main.cpp)
target_link_libraries(poker_train PRIVATE Poker::Core)
poker_enable_warnings(poker_train)
poker_enable_sanitizers(poker_train)

add_executable(poker_cli
    interfaces/cli/main.cpp
)

target_link_libraries(poker_cli
    PRIVATE
        poker_cli_lib
)

poker_enable_warnings(poker_cli)
poker_enable_sanitizers(poker_cli)

# --------------------------------------------------
# Web adapter: JSON API + server for the React client (DECISIONS.md D-24)
# --------------------------------------------------

option(POKER_BUILD_WEB "Build the web API server (fetches nlohmann/json and cpp-httplib)" ON)

if(POKER_BUILD_WEB)
    include(FetchContent)

    # Header-only libraries: download only, do not run their own CMake projects.
    FetchContent_Declare(
        nlohmann_json
        URL https://github.com/nlohmann/json/archive/refs/tags/v3.11.3.zip
        SOURCE_SUBDIR _headers_only
    )
    FetchContent_Declare(
        cpp_httplib
        URL https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.18.3.zip
        SOURCE_SUBDIR _headers_only
    )
    FetchContent_MakeAvailable(nlohmann_json cpp_httplib)

    add_library(poker_web_lib STATIC interfaces/web/WebApi.cpp interfaces/web/GameJournal.cpp)
    target_include_directories(poker_web_lib PUBLIC interfaces/web)
    # SYSTEM: third-party headers must not trigger our warning flags.
    target_include_directories(poker_web_lib SYSTEM PUBLIC ${nlohmann_json_SOURCE_DIR}/include)
    target_link_libraries(poker_web_lib PUBLIC Poker::Core)
    poker_enable_warnings(poker_web_lib)
    poker_enable_sanitizers(poker_web_lib)

    add_executable(poker_web interfaces/web/main.cpp)
    target_include_directories(poker_web SYSTEM PRIVATE ${cpp_httplib_SOURCE_DIR})
    target_compile_definitions(poker_web PRIVATE POKER_GUI_DIST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/interfaces/gui/dist")
    target_link_libraries(poker_web PRIVATE poker_web_lib)
    find_package(Threads REQUIRED)
    target_link_libraries(poker_web PRIVATE Threads::Threads)
    poker_enable_warnings(poker_web)
    poker_enable_sanitizers(poker_web)

    # Accounts (DECISIONS.md D-31) need libpq and libsodium. Without them everything else still builds.
    option(POKER_BUILD_ACCOUNTS "Build user accounts (needs libpq and libsodium)" ON)
    if(POKER_BUILD_ACCOUNTS)
        find_path(LIBPQ_INCLUDE_DIR libpq-fe.h HINTS /opt/homebrew/opt/libpq/include /usr/local/opt/libpq/include PATH_SUFFIXES postgresql)
        find_library(LIBPQ_LIBRARY pq HINTS /opt/homebrew/opt/libpq/lib /usr/local/opt/libpq/lib)
        find_path(SODIUM_INCLUDE_DIR sodium.h HINTS /opt/homebrew/opt/libsodium/include /usr/local/opt/libsodium/include)
        find_library(SODIUM_LIBRARY sodium HINTS /opt/homebrew/opt/libsodium/lib /usr/local/opt/libsodium/lib)
        if(LIBPQ_INCLUDE_DIR AND LIBPQ_LIBRARY AND SODIUM_INCLUDE_DIR AND SODIUM_LIBRARY)
            add_library(poker_accounts_lib STATIC interfaces/web/AccountService.cpp interfaces/web/PostgresUserStore.cpp)
            target_include_directories(poker_accounts_lib SYSTEM PRIVATE ${LIBPQ_INCLUDE_DIR} ${SODIUM_INCLUDE_DIR})
            # Headers only from the web adapter: its library is linked by the programs themselves.
            target_include_directories(poker_accounts_lib PUBLIC interfaces/web)
            target_include_directories(poker_accounts_lib SYSTEM PUBLIC ${nlohmann_json_SOURCE_DIR}/include)
            target_link_libraries(poker_accounts_lib PRIVATE ${LIBPQ_LIBRARY} ${SODIUM_LIBRARY})
            poker_enable_warnings(poker_accounts_lib)
            poker_enable_sanitizers(poker_accounts_lib)
            target_link_libraries(poker_web PRIVATE poker_accounts_lib)
            target_compile_definitions(poker_web PRIVATE POKER_HAS_ACCOUNTS)
        else()
            message(STATUS "libpq or libsodium not found: building without accounts")
        endif()
    endif()
endif()

# --------------------------------------------------
# Testing
# --------------------------------------------------

if(POKER_BUILD_TESTS)
    include(CTest)

    enable_testing()

    include(FetchContent)

    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
    )

    FetchContent_MakeAvailable(googletest)

    add_executable(poker_tests
        tests/unit/application/BotPlayerTests.cpp
        tests/unit/application/BotPolicyTests.cpp
        tests/unit/cli/ActionParserTests.cpp
        tests/unit/cli/CliApplicationTests.cpp
        tests/unit/cli/CliOptionsTests.cpp
        tests/unit/cli/CliRendererTests.cpp
        tests/unit/common/core_smoke_test.cpp
        tests/unit/common/ResultTests.cpp
        tests/unit/common/SeededRandomProviderTests.cpp
        tests/unit/domain/CardTests.cpp
        tests/unit/domain/ChipAmountTests.cpp
        tests/unit/domain/DeckTests.cpp
        tests/unit/domain/GameConfigTests.cpp
        tests/unit/domain/HandTests.cpp
        tests/unit/domain/PlayerTests.cpp
        tests/unit/engine/CardDealerTests.cpp
        tests/unit/engine/BettingEngineTests.cpp
        tests/unit/engine/DealerManagerTests.cpp
        tests/unit/engine/PotManagerTests.cpp
        tests/unit/engine/GameEngineTests.cpp
        tests/unit/engine/GameScenarioTests.cpp
        tests/unit/engine/DrawScenarioTests.cpp
        tests/unit/engine/OmahaScenarioTests.cpp
        tests/unit/engine/PhaseTransitionsTests.cpp
        tests/unit/engine/SeatOrderTests.cpp
        tests/unit/engine/TurnManagerTests.cpp
        tests/unit/evaluation/HandComparatorTests.cpp
        tests/unit/evaluation/HandEvaluatorExhaustiveTests.cpp
        tests/unit/evaluation/HandEvaluatorInvariantTests.cpp
        tests/unit/evaluation/HandEvaluatorTests.cpp
        tests/unit/evaluation/ShowdownEvaluatorTests.cpp
        tests/unit/rules/GameRulesTests.cpp
        tests/simulation/BettingSimulationTests.cpp
        tests/simulation/EngineSimulationTests.cpp
        tests/simulation/DrawSimulationTests.cpp
    )

    target_link_libraries(poker_tests
        PRIVATE
            poker_cli_lib
            GTest::gtest_main
    )

    target_include_directories(poker_tests PRIVATE tests/fixtures)

    if(POKER_BUILD_WEB)
        target_sources(poker_tests PRIVATE tests/unit/web/WebApiTests.cpp)
        target_link_libraries(poker_tests PRIVATE poker_web_lib)
        if(TARGET poker_accounts_lib)
            target_sources(poker_tests PRIVATE tests/unit/web/AccountTests.cpp)
            target_link_libraries(poker_tests PRIVATE poker_accounts_lib)
        endif()
    endif()

    poker_enable_warnings(poker_tests)
    poker_enable_sanitizers(poker_tests)

    include(GoogleTest)

    gtest_discover_tests(poker_tests)
endif()
