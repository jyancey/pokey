# Copilot Instructions for Pokey Chess Engine

## Project Overview
Pokey is a single-binary chess engine written in C, designed both for learning how to write a chess engine and for playing against to improve one's chess skills. The codebase is organized into:
- `src/`: Engine source files
- `inc/`: Public headers (API surface, Doxygen docs)
- `tests/`: Unit tests and test runner
- `docs/doxygen/`: Generated API documentation (HTML)

## Build & Test Workflows
- **Build engine:** `make` (produces `pokey` binary)
- **Run unit tests:**
  - Build: `make unit_tests`
  - Run: `./unit_tests`
- **ASAN-enabled tests:**
  - Build: `make unit_tests_asan`
  - Run: `./unit_tests_asan`
- **Generate docs:** `make docs` (output: `docs/doxygen/html/index.html`)
- **Clean artifacts:** `make clean` or `make real-clean`

## Key Architectural Patterns
- **Headers as API contracts:** All public interfaces are defined in `inc/*.h`. Doxygen uses these for documentation. Implementation files in `src/` should avoid duplicating header comments.
- **Single-threaded search:** The engine defaults to one search thread. Threading options are exposed via UCI but not yet multi-threaded internally.
- **UCI Protocol:** The engine communicates with GUIs (e.g., Pawn Appetit) using the UCI protocol. See `src/uci.c` and related headers for command handling.
- **Test runner:** All unit tests are run via `tests/test_runner.c`. Individual test files are included in the runner via the Makefile.

## Project-Specific Conventions
- **Doxygen:** Both header and source files are used for API documentation. JavaStyle comments explaining functions are placed at the function level in source files, not in header files.
- **No external dependencies:** The engine is self-contained except for standard C libraries and optional AddressSanitizer.
- **Generated docs are not tracked:** `docs/doxygen/` is ignored by `.gitignore`.

## Integration Points
- **UCI GUI:** To use with a GUI, point the engine path to the built `pokey` binary. No extra command-line args required.
- **Doxygen:** Run `make docs` to generate API docs locally.

## Examples
- To build and run tests:
  ```bash
  make unit_tests
  ./unit_tests
  ```
- To generate documentation:
  ```bash
  make docs
  # Open docs/doxygen/html/index.html in browser
  ```

## References
- `README.md`: Quickstart, build/test instructions
- `inc/`: API contracts and documentation
- `src/`: Engine implementation
- `tests/`: Test suites and runner
- `Makefile`: Build and test targets

---

