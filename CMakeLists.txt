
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

    poker_enable_warnings(poker_tests)
    poker_enable_sanitizers(poker_tests)

    include(GoogleTest)

    gtest_discover_tests(poker_tests)
endif()
