# Pokey — A Small Poorly Krafted Chess Engine

Pokey is a small, single-binary chess engine implemented in C for learning and experimentation. It uses the NegaScout (Principal Variation Search) algorithm for move selection, enhanced with innovative MCTS-based move ordering.

## Quick Start

### Getting the Code

```bash
git clone https://github.com/username/pokey.git
cd pokey
```

### Building from Source

Requirements:

- C compiler compatible with C23 (clang recommended)
- GNU Make
- (optional) AddressSanitizer for debug builds
- (optional) Doxygen for API documentation

Build the engine:

```bash
make -j
```

The binary will be created as `./pokey` in the root directory.

### Running Tests

Quick test suite:

```bash
make unit_tests -j
./unit_tests
```

Memory safety checks with AddressSanitizer:

```bash
make unit_tests_asan -j
./unit_tests_asan
```

UCI protocol verification:

```bash
make test_uci
```

## Features

- NegaScout (Principal Variation Search) algorithm
- Iterative deepening search
- UCI protocol support
- Fast board evaluation
- Simple, readable C codebase
- MCTS-based move ordering prior (always on)

Recent improvements:

- Enhanced MCTS integration with better UCT selection
- Defensive hardening across the codebase
- Improved memory management and safety checks

## Repository Structure

- `src/` - Engine source files
- `inc/` - Public header files
- `tests/` - Unit tests and test infrastructure
- `docs/` - Documentation and architecture details
- `docs/doxygen/` - Generated API documentation (not tracked)

## Development

### Key Make Targets

- `make` - Build the engine
- `make test` - Build and run all tests
- `make unit_tests` - Build test runner only
- `make run_one TEST=<name>` - Run a single test
- `make lint` - Run static analysis
- `make docs` - Generate API documentation
- `make clean` / `make realclean` - Clean build artifacts

### Documentation

Generate HTML API docs:

```bash
make docs
```

Browse at `docs/doxygen/html/index.html`

For architecture and implementation details, see:

- `docs/Engine_Architecture_and_Implementation.md`
- `docs/UCI_Interface.md`

## Using with Chess GUIs

Pokey implements the Universal Chess Interface (UCI) protocol and works with any UCI-compatible GUI.

### GUI Setup Steps

1. Add a new engine in your chess GUI
2. Select UCI as the protocol
3. Point to the `pokey` executable (use absolute path)
4. Configure engine options:
   - Hash: 32 (or higher if available)
   - Threads: 1 (single-threaded)
   - Ponder: off (unless you want background analysis)

### Tested Chess GUIs

- Pawn Appetit
- Arena
- Cutechess
- BanksiaGUI

### Command Line Usage

Direct UCI interaction:

```bash
./pokey
uci
setoption name Hash value 32
isready
position startpos
go depth 10
quit
```

## Contributing

- Follow the header-first documentation approach
- Keep implementation comments focused and non-redundant
- Run tests before submitting changes
- See CONTRIBUTING.md for details

## License

This project is licensed under the terms found in the copyright headers of each source file.

## Architecture Details

For a deep dive into Pokey's implementation, including the board representation, search algorithm, evaluation function, and MCTS integration, see `docs/Engine_Architecture_and_Implementation.md`.
