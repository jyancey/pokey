# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

Pokey is a small chess engine implemented in C using the NegaScout (Principal Variation Search) algorithm. The codebase is structured around a single-binary architecture with clear separation between board representation, search algorithms, UCI protocol handling, and testing infrastructure.

## Development Commands

### Build Commands
- `make` or `make all` - Build the main engine binary (`pokey`)
- `make debug` - Build debug-friendly engine with symbols and no optimizations
- `make unit_tests` - Build the combined unit test runner
- `make unit_tests_asan` - Build ASAN-enabled test runner for memory debugging
- `make run_one TEST=<name>` - Build single test executable for fast iteration (e.g., `make run_one TEST=make_unmake`)

### Test Commands
- `make test` - Build engine and tests, then run full test suite
- `make test_asan` - Build and run ASAN-enabled tests
- `make test_uci` - Run UCI protocol and perft shell script tests
- `./unit_tests` - Run the test binary directly
- `./run_<testname>` - Run individual test after building with `make run_one`

### Quality & Documentation
- `make lint` - Run clang-tidy on engine sources (falls back to syntax-only if clang-tidy unavailable)
- `make lint_file FILE=src/search.c` - Lint a single file
- `make lint_search` - Convenience target to lint the search module
- `make docs` - Generate Doxygen documentation (requires doxygen)
- `make clean` - Remove build artifacts
- `make real-clean` - Remove build artifacts, engine binary, and logs
- `make docs-clean` - Remove generated documentation

### Environment Variables
- `CI_STRICT=1` - Enable additional strict warning flags
- `VERBOSE_UCI=1` - Enable verbose UCI protocol echoing for debugging

## Architecture Overview

### Core Components

**Board Representation & Move Generation** (`src/board.c`, `src/board_move.c`, `src/movegen.c`):
- Fast board representation with efficient move generation
- Make/unmake move functionality for search tree traversal
- Legal move validation and castling rights handling

**Search Engine** (`src/search.c`, `src/search_helpers.c`):
- NegaScout (Principal Variation Search) algorithm implementation
- Iterative deepening with time management
- Principal variation tracking and UCI output

**MCTS Integration** (`src/mcts.c`):
- Lightweight MCTS-based move ordering (always enabled)
- Modest budgets for fast, predictable performance
- Blends with traditional alpha-beta search for improved move ordering

**UCI Protocol** (`src/uci.c`, `src/uci_*.c`):
- Full UCI protocol implementation for chess GUI integration
- Position parsing, time control, and option handling
- Separate modules for move parsing, position setup, and time management

**Evaluation** (`src/board_eval.c`):
- Position evaluation function
- Material and positional assessment

**Book & Transposition** (`src/book.c`, `src/transposition.c`):
- Opening book support with simple.book format
- Transposition table for search optimization

### Key Headers (`inc/`)
- `board.h` - Core board representation and move structures
- `search.h` - Search algorithm interfaces and result structures
- `uci.h` - UCI protocol handling
- `mcts.h` - MCTS move ordering interface
- `constants.h` - Engine-wide constants and configuration

### Testing Infrastructure (`tests/`)
- Comprehensive unit test suite using custom test framework
- Property-based testing with vendored Theft library
- Integration tests for UCI protocol and perft validation
- Memory safety testing with AddressSanitizer support

## Code Conventions

### Language & Standards
- Written in C23 with clang as the primary compiler
- Strict warning flags enabled (`-Wall -Wextra -Wpedantic -Werror`)
- Safety hardening applied throughout (pointer arithmetic uses `ptrdiff_t`, checked snprintf returns)

### Documentation Style
- Public API documented in header files (`inc/*.h`) using Doxygen
- Implementation comments kept minimal to avoid duplication
- See `docs/Comment_Style.md` for detailed conventions

### Memory Management
- Per-thread arena allocator with malloc fallback tracking
- Defensive programming with bounds checking
- ASAN builds available for memory debugging

## Development Workflow

### Fast Iteration Pattern
For targeted changes affecting specific functionality:
1. Edit source files using existing patterns and conventions
2. Use `make run_one TEST=<relevant_test>` for rapid feedback
3. Run `./run_<test>` to execute the focused test
4. Once test passes, run full suite with `make test`

### Memory/UB Investigation
1. `make test_asan` to build with sanitizers
2. `./unit_tests_asan` to run instrumented tests
3. Address any reported issues before proceeding

### Full Validation Cycle
1. `make test` - Complete build and test cycle
2. `make test_uci` - UCI protocol validation
3. `make lint` - Static analysis (when touching multiple files)
4. `make docs` - Documentation generation (when changing headers)

## Important Files & Patterns

### Build System
- `Makefile` - Central build configuration with explicit source lists
- Separate object compilation with proper dependency tracking
- ASAN and debug build variants with appropriate flags

### Configuration
- `.clang-tidy` - Static analysis configuration
- `Doxyfile` - Documentation generation settings
- `simple.book` - Opening book in simple format
- `compile_commands.json` - For IDE integration

### Documentation
- `docs/How_It_Works.md` - Detailed engine implementation guide
- `docs/UCI_Interface.md` - UCI protocol documentation
- `docs/Coding_Types.md` - Type system conventions
- Generated Doxygen output in `docs/doxygen/` (not tracked)

## Notes for Claude Code

- Always check existing patterns before introducing new code
- Follow the explicit source lists in the Makefile when adding new files  
- Use the focused test runner (`make run_one`) for rapid iteration
- Headers in `inc/` are the authoritative source for API documentation
- The engine uses custom arena allocation - be mindful of memory patterns
- MCTS integration is always-on for move ordering - understand its role before modifying search
- UCI protocol compliance is critical - test with `make test_uci` after protocol changes