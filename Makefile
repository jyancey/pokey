# Makefile - Build for Pokey
#
# - Builds the engine and a single combined unit_tests binary that links the real
#   UCI implementation so integration-style tests can run inside the test runner.
# - Keeps an ASAN target for debugging.
#
# Copyright (C) 2025 John Yancey
#

# Compiler and flags
CC := clang
CFLAGS := \
	-Wall \
	-Wextra \
	-Wpedantic \
	-Wshadow \
	-Wcast-align \
	-Wstrict-prototypes \
	-std=c23 \
	-O2 \
	-fno-common \
	-fstack-protector-strong

LDFLAGS := -pthread

# Engine sources
ENGINE_SRCS := \
	main.c \
	board.c \
	board_eval.c \
	board_fen.c \
	board_move.c \
	movegen.c \
	search.c \
	uci.c \
	uci_move.c \
	uci_time.c \
	uci_position.c

ENGINE_OBJS := $(ENGINE_SRCS:.c=.o)
TARGET := pokey

# Unit test sources (explicit list to keep stable ordering)
UNIT_TEST_SRCS := \
	tests/legal_tests.c \
	tests/extended_tests.c \
	tests/precise_tests.c \
	tests/extra_precise_tests.c \
	tests/board_tests.c \
	tests/make_unmake_tests.c \
	tests/castling_rights_tests.c \
	tests/fen_malformed_tests.c \
	tests/copy_into_engine_board_test.c \
	tests/attack_tests.c \
	tests/ponder_tests.c \
	tests/integration_ponder.c
UNIT_RUNNER := tests/test_runner.c

.PHONY: all clean test unit_tests unit_tests_asan lint uci_smoke uci_ponder

.all: $(TARGET)

# Build the main engine
$(TARGET): $(ENGINE_OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

# Build a single test runner binary that uses the real UCI implementation
# (do NOT include main.c here; tests/test_runner.c provides test `main`).
unit_tests: $(filter-out main.o,$(ENGINE_OBJS)) $(UNIT_TEST_SRCS) $(UNIT_RUNNER)
	$(CC) $(CFLAGS) -I. -o $@ board.c board_eval.c board_fen.c board_move.c movegen.c search.c uci.c uci_move.c uci_time.c uci_position.c $(UNIT_TEST_SRCS) $(UNIT_RUNNER)

# ASAN-enabled test build
unit_tests_asan: CFLAGS += -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
unit_tests_asan: clean
	$(CC) $(CFLAGS) -I. -o unit_tests_asan board.c board_eval.c board_fen.c board_move.c movegen.c search.c uci.c uci_move.c uci_time.c uci_position.c $(UNIT_TEST_SRCS) $(UNIT_RUNNER)

# Convenience: build+run tests
uci_smoke: $(TARGET)
	sh tests/test_uci.sh

test: $(TARGET) unit_tests uci_smoke
	sh tests/test_uci_extended.sh
	sh tests/test_uci_ponder.sh
	sh tests/test_perft.sh
	./unit_tests

# Simple implicit rule
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(ENGINE_OBJS) $(TARGET) unit_tests unit_tests_asan

lint:
	@command -v clang-tidy >/dev/null 2>&1 && \
	  (clang-tidy $(ENGINE_SRCS) -- -I. || true) || \
	  (echo "clang-tidy not found; running clang -fsyntax-only" && \
	   $(CC) $(CFLAGS) -fsyntax-only $(ENGINE_SRCS) || true)
