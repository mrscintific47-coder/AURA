cmake_minimum_required(VERSION 3.20)
project(AURA VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ── Compiler warnings ──────────────────────────────────────────────────────────
add_compile_options(-Wall -Wextra -Wpedantic)

# ── Catch2 (fetched automatically, zero manual install) ───────────────────────
include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.5.4
)
FetchContent_MakeAvailable(Catch2)

# ── Library: aura_core (all compiler passes, no main) ─────────────────────────
add_library(aura_core STATIC
    src/source_manager.cpp
    src/lexer.cpp
    src/ast.cpp
    src/parser.cpp
    src/ast_printer.cpp
    src/symbol_table.cpp
    src/semantic.cpp
    src/dim_vec.cpp
    src/dim_checker.cpp
    src/cfg.cpp
    src/cfg_builder.cpp
    src/interpreter.cpp
    src/interval.cpp
    src/interval_engine.cpp
)
target_include_directories(aura_core PUBLIC include)

# ── Executable: aura ──────────────────────────────────────────────────────────
add_executable(aura src/main.cpp)
target_link_libraries(aura PRIVATE aura_core)

# ── Tests ─────────────────────────────────────────────────────────────────────
enable_testing()

add_executable(test_lexer
    tests/test_lexer.cpp
)
target_link_libraries(test_lexer PRIVATE aura_core Catch2::Catch2WithMain)

add_executable(test_parser
    tests/test_parser.cpp
)
target_link_libraries(test_parser PRIVATE aura_core Catch2::Catch2WithMain)

add_executable(test_semantic
    tests/test_semantic.cpp
)
target_link_libraries(test_semantic PRIVATE aura_core Catch2::Catch2WithMain)

add_executable(test_dim
    tests/test_dim.cpp
)
target_link_libraries(test_dim PRIVATE aura_core Catch2::Catch2WithMain)

add_executable(test_interp
    tests/test_interp.cpp
)
target_link_libraries(test_interp PRIVATE aura_core Catch2::Catch2WithMain)

add_executable(test_interval
    tests/test_interval.cpp
)
target_link_libraries(test_interval PRIVATE aura_core Catch2::Catch2WithMain)

add_executable(test_phase7
    tests/test_phase7.cpp
)
target_link_libraries(test_phase7 PRIVATE aura_core Catch2::Catch2WithMain)

# ── Phase 8: test suite ────────────────────────────────────────────────────────
add_executable(test_phase8
    tests/test_phase8.cpp
)
target_link_libraries(test_phase8 PRIVATE aura_core Catch2::Catch2WithMain)

# ── Phase 8: evaluation runner (not a Catch2 test; standalone CLI tool) ────────
add_executable(eval_runner tools/eval_runner.cpp)
target_include_directories(eval_runner PRIVATE include)

# ── Phase 9: regression / polish test suite ───────────────────────────────────
add_executable(test_phase9
    tests/test_phase9.cpp
)
target_link_libraries(test_phase9 PRIVATE aura_core Catch2::Catch2WithMain)

include(CTest)
include(Catch)
catch_discover_tests(test_lexer)
catch_discover_tests(test_parser)
catch_discover_tests(test_semantic)
catch_discover_tests(test_dim)
catch_discover_tests(test_interp)
catch_discover_tests(test_interval)
catch_discover_tests(test_phase7)
# Phase 8/9 test names contain special chars; use plain add_test instead of discover.
add_test(NAME test_phase8 COMMAND test_phase8)
add_test(NAME test_phase9 COMMAND test_phase9)
