# Makefile for building the pokey chess engine and its unit tests

# Compiler and flags
# Prefer clang on macOS and enable a slightly stricter warning set and lightweight hardening
CC = clang
CFLAGS = -Wall -Wextra -Wpedantic -Wshadow -Wcast-align -Wstrict-prototypes -std=c23 -O2 -fno-common -fstack-protector-strong
TARGET = pokey
LDFLAGS = -pthread
# Source files
SOURCES = main.c board.c board_eval.c board_fen.c board_move.c movegen.c search.c uci.c uci_move.c uci_time.c uci_position.c
OBJECTS = $(SOURCES:.c=.o)

# Build the main pokey executable
$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

# Unit test sources (explicit list) — keep stable order and avoid test helpers
UNIT_SOURCES = tests/legal_tests.c tests/extended_tests.c tests/precise_tests.c tests/extra_precise_tests.c tests/board_tests.c tests/make_unmake_tests.c tests/castling_rights_tests.c tests/fen_malformed_tests.c tests/copy_into_engine_board_test.c tests/attack_tests.c
UNIT_OBJECTS = $(UNIT_SOURCES:.c=.o)

unit_tests: $(SOURCES) $(UNIT_SOURCES)
	# Build unit_tests (test runner) without main.c and uci.c to avoid duplicate main()
	$(CC) $(CFLAGS) -I. -o unit_tests board.c board_eval.c board_fen.c board_move.c movegen.c search.c uci_move.c uci_time.c uci_position.c tests/test_stubs.c $(UNIT_SOURCES) $(UNIT_RUNNER)

UNIT_RUNNER = tests/test_runner.c

# ASAN build for static/dynamic analysis
unit_tests_asan: CFLAGS += -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
unit_tests_asan: clean
	$(CC) $(CFLAGS) -I. -o unit_tests_asan board.c board_eval.c board_fen.c board_move.c movegen.c search.c uci_move.c uci_time.c uci_position.c tests/test_stubs.c $(UNIT_SOURCES) $(UNIT_RUNNER)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET) unit_tests unit_tests_asan

test: $(TARGET) unit_tests
	sh test_uci.sh
	./unit_tests

lint:
	@command -v clang-tidy >/dev/null 2>&1 && \
	  (clang-tidy $(SOURCES) -- -I. || true) || \
	  (echo "clang-tidy not found; running clang -fsyntax-only" && \
	   $(CC) $(CFLAGS) -fsyntax-only $(SOURCES) || true)

love:
	@echo "not war!"

.PHONY: clean lint love
