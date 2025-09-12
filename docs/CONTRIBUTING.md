# Contributing to Pokey Chess Engine

Thank you for your interest in contributing to Pokey! This document provides guidelines and workflows for contributing to the project.

## Development Environment

### Requirements

- C compiler compatible with C23 (clang recommended)
- GNU Make
- (optional) AddressSanitizer for memory safety validation
- (optional) Doxygen for API documentation generation
- Git for version control

### Getting Started

1. Fork the repository
2. Clone your fork:

   ```bash
   git clone https://github.com/YOUR_USERNAME/pokey.git
   cd pokey
   ```

3. Build and test:

   ```bash
   make -j
   make unit_tests
   ./unit_tests
   ```

## Code Style and Standards

### C Language Standards

- Code must be C23 compliant
- No compiler-specific extensions
- All warnings treated as errors (`-Werror`)
- Strict type safety enforcement

### Safety Requirements

1. **Memory Safety**
   - All pointer arithmetic must use `ptrdiff_t` before unsigned casts
   - Buffer operations must check `snprintf`/`vsnprintf` return values
   - Array bounds must be validated before indexing
   - Memory allocations must include overflow checks

2. **Error Handling**
   - Functions should return error codes for recoverable errors
   - Use assertions for invariant violations
   - Document error conditions in header files

### Documentation

1. **Header Files**
   - All public APIs must be documented in header files
   - Use Doxygen-compatible comment style
   - Document parameters, return values, and error conditions
   - Include usage examples for complex interfaces

2. **Implementation Files**
   - Keep implementation comments focused on non-obvious logic
   - Avoid duplicating header documentation
   - Document performance considerations

Example header documentation:

```c
/**
 * @brief Evaluates the current board position
 * @param board Pointer to the board state
 * @return Score in centipawns from the side-to-move perspective
 * @note Positive scores favor the side to move
 */
int evaluate_board(const Board *board);
```

## Testing Requirements

1. **Unit Tests**
   - New features require unit tests
   - Tests should cover normal cases and edge cases
   - Use property-based testing where appropriate
   - Run tests with AddressSanitizer periodically

2. **Test Coverage**
   - All public APIs must have test coverage
   - Critical paths must include edge case tests
   - UCI protocol changes need integration tests

3. **Performance Testing**
   - Search speed regression tests
   - Memory usage monitoring
   - UCI protocol timing verification

## Pull Request Process

1. **Before Submitting**
   - Ensure all tests pass: `make test`
   - Run ASAN checks: `make unit_tests_asan`
   - Verify documentation accuracy
   - Check code formatting

2. **PR Requirements**
   - Clear description of changes
   - Reference any related issues
   - Document API changes
   - Include test coverage
   - Note any performance impacts

3. **Review Process**
   - Code review required
   - All CI checks must pass
   - Documentation updates verified
   - ASAN tests must pass

## Development Workflow

1. **Feature Development**

   ```bash
   git checkout -b feature/your-feature-name
   # Make changes
   make
   make test
   make unit_tests_asan
   ./unit_tests_asan
   ```

2. **Commit Guidelines**

   - Use clear, descriptive commit messages
   - Keep commits focused and atomic
   - Reference issues where appropriate

3. **Code Organization**

   - New features go in appropriate `src/` files
   - Public APIs declared in `inc/` headers
   - Tests added to `tests/` directory
   - Documentation updates in `docs/`

## Architecture and Design

Before making significant changes, review:

- `docs/Engine_Architecture_and_Implementation.md` for system design
- `docs/UCI_Interface.md` for protocol details
- Relevant header files for component interfaces

## Quality Checklist

Before submitting changes, verify:

1. **Code Quality**
   - No compiler warnings
   - ASAN tests pass
   - Consistent code style
   - Clear naming conventions

2. **Documentation**
   - Header documentation complete
   - Architecture docs updated if needed
   - Test cases documented
   - Change impact described

3. **Testing**
   - Unit tests added/updated
   - ASAN tests pass
   - Performance impact checked
   - UCI compliance verified

4. **Safety**
   - Memory safety verified
   - Error handling complete
   - Input validation thorough
   - No undefined behavior

## Getting Help

- Check existing documentation first
- Search issues for similar problems
- Ask questions in pull requests
- Be specific about problems

## License

By contributing, you agree that your contributions will be licensed under the same terms as the project (see source file headers).
