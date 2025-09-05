# Copilot Instructions for Pokey Chess Engine

## Project Overview
Pokey is a single-binary chess engine written in C, designed both for learning how to write a chess engine and for playing against to improve one's chess skills. The codebase is organized into:
- `src/`: Engine source files
- `inc/`: Public headers (API surface, Doxygen docs)
- `tests/`: Unit tests and test runner
- `docs/`: Design docs and notes
- `docs/doxygen/`: Generated API documentation (HTML)

## Chat Guidelines
- Focus on the Pokey chess engine codebase and its architecture.
- Provide explanations, code snippets, and examples relevant to Pokey.
- Avoid discussing unrelated topics or external libraries not used in Pokey.
- In response output don't use tables, they are not rendered correctly.
- When referencing files or directories, use relative paths from the project root.
- When providing code snippets, use triple backticks with the appropriate language tag (e.g., ```c for C code).
- When suggesting commands, use triple backticks with `sh` tag (e.g., ```sh).
- For build and test commands, use triple backticks with `sh` tag (e.g., ```sh).


## Build & Test Workflows
  - Build: `make unit_tests`
  - Run: `./unit_tests`
### Test coverage

- Writing tests
  - Name test files with the `*_test.c` suffix and place them in `tests/`.

- Adding tests to the build
  - Add your new test file to the list of test sources in the `Makefile` so it is compiled/linked into the `unit_tests` binary (the project includes tests into `tests/test_runner.c` via the Makefile).
  - Run the tests locally with:

```sh
make unit_tests
./unit_tests
```

- Notes on coverage metrics
  - There is no automated coverage tool configured by default. If you want line coverage, consider building with `-fprofile-arcs -ftest-coverage`/`--coverage` and using `gcov`/`lcov`.

### Debugging

- AddressSanitizer (ASAN)
  - Use the ASAN-enabled test target to catch memory errors:

```sh
make unit_tests_asan
./unit_tests_asan
```

- Debug builds and gdb
  - If you need a debug build with symbols, enable `-g` in `CFLAGS` (or edit the `Makefile` to add a debug target), then run:

```sh
gdb --args ./pokey [uci|other-args]
```

- Debugging tests
  - Run the test binary under the debugger if a failing test is hard to reproduce:

```sh
gdb --args ./unit_tests
```

- Logging and quick tips
  - The project contains `src/log.c` / `inc/log.h` — use or extend logging for reproducible traces.
  - Prefer small, focused tests that reproduce the bug; add assertions to narrow the failure.
  - Build: `make unit_tests_asan`
  - Run: `./unit_tests_asan`
  - `make clean`: removes object files and test binaries. 
  - `make realclean`: removes everything, including the binary and generated docs.

## Key Architectural Patterns
- **Headers as API contracts:** All public interfaces are defined in `inc/*.h`. Doxygen uses these for documentation. Implementation files in `src/` should avoid duplicating header comments.
- **Single-threaded search:** The engine defaults to one search thread. Threading options are exposed via UCI but not yet multithreaded internally.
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
  ```sh
  make unit_tests
  ./unit_tests
  ```
- To generate documentation:
  ```sh
  make docs
  # Open docs/doxygen/html/index.html in browser
  ```

## References
- `README.md`: Quickstart, build/test instructions
- `docs/`: Design docs and notes
- `docs/doxygen/`: Generated API docs
- `inc/`: API contracts and documentation
- `src/`: Engine implementation
- `tests/`: Test suites and runner
- `Makefile`: Build and test targets
- `.github/`: GitHub workflows and issue templates

---

