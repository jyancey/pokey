# vim: set ts=4 sw=4 et:
# @(#)Makefile - Build file for Pokey
#
# Builds the engine and a single combined unit_tests binary that links the real
# UCI implementation so integration-style tests can run inside the test runner.
# Keeps an ASAN target for debugging.
#
# Copyright (C) 2025 John Yancey
#

# Chess Engine's name
TARGET := pokey

# Compiler and flags
CC := clang
# Warning flags grouped for readability and reuse. Remove overly noisy flags
# (e.g. -Wfloat-equal) from the default developer build if they cause churn.
WARN_FLAGS := \
	-Wall \
	-Wextra \
	-Wpedantic \
	-Werror \
	-Wunused-function \
	-Wunused-variable \
	-Wunused-parameter \
	-Wsign-conversion \
	-Wnull-dereference \
	-Wdouble-promotion \
	-Wformat=2 \
	-Wmissing-prototypes \
	-Wstrict-overflow=2 \
	-Wcast-qual \
	-Wwrite-strings \
	-Wpointer-arith \
	-Wbad-function-cast \
	-Wstrict-aliasing=2 \
	-Wundef \
	-Wredundant-decls \
	-Wshadow \
	-Wcast-align \
	-Wstrict-prototypes

# Default CFLAGS use the grouped warning flags.
CFLAGS := $(WARN_FLAGS) \
	-std=c23 -O2 -fno-common \
	-fstack-protector-strong

# Debug/sanitizer flags for local development; use via a dedicated target
# or by running `make unit_tests_asan` which already exists. Kept here for
# convenience.
DEBUG_CFLAGS := $(WARN_FLAGS) \
	-std=c23 -g -O0 -DDEBUG \
	-fsanitize=address,undefined \
	-fno-omit-frame-pointer

# Enable verbose UCI echoing when building with VERBOSE_UCI=1
ifneq ($(VERBOSE_UCI),)
CFLAGS += -DVERBOSE_UCI
endif
LDFLAGS := -pthread

# Engine sources
ENGINE_SRCS := \
	src/main.c \
	src/board.c \
	src/board_eval.c \
	src/board_fen.c \
	src/board_move.c \
	src/movegen.c \
	src/search.c \
	src/mcts.c \
	src/search_helpers.c \
	src/uci.c \
	src/log.c \
	src/uci_move.c \
	src/uci_time.c \
	src/uci_position.c

ENGINE_OBJS := $(ENGINE_SRCS:.c=.o)

# Unit test sources (explicit list to keep stable ordering)
UNIT_TEST_SRCS := \
	tests/attack_test.c \
	tests/board_test.c \
	tests/fen_malformed_test.c \
	tests/fen_extra_test.c \
	tests/uci_move_roundtrip_test.c \
	tests/uci_test.c \
	tests/legal_test.c \
	tests/castling_rights_test.c \
	tests/copy_into_engine_board_test.c \
	tests/search_helpers_test.c \
	tests/move_list_allocator_test.c \
	tests/move_list_allocator_variants_test.c \
	tests/make_unmake_test.c \
	tests/precise_test.c \
	tests/extra_precise_test.c \
	tests/extended_test.c \
	tests/mcts_test.c \
	tests/ponder_test.c \
	tests/integration_ponder_test.c

UNIT_RUNNER := tests/test_runner.c

# -----------------------------------------------------------------------------
# Theft upstream auto-fetch
# -----------------------------------------------------------------------------
# CI clones this repository fresh, so the vendored Theft sources may not be
# present. Instead of committing the upstream project, fetch it on demand the
# first time a build that needs it runs. This keeps the repository lean while
# still allowing fully automated builds.
#
# You can pin to a specific tag or commit for reproducibility by overriding
# THEFT_CLONE_REF (env or make var). Example:
#   make THEFT_CLONE_REF=v0.6.0 unit_tests
# or in CI job `env: THEFT_CLONE_REF: <commit-sha>`
# Default uses the upstream default branch (master) which is less reproducible.
THEFT_DIR := $(wildcard tests/vendor/theft_upstream)
THEFT_CLONE_REF ?= master

theft-fetch: $(THEFT_DIR)

# Create the directory by cloning if it doesn't already exist (or looks empty).
$(THEFT_DIR):
	@if [ ! -d "$(THEFT_DIR)/src" ]; then \
		echo "[theft] fetching upstream ($(THEFT_CLONE_REF))..."; \
		rm -rf "$(THEFT_DIR)"; \
		git clone --depth 1 --branch "$(THEFT_CLONE_REF)" https://github.com/silentbicycle/theft.git "$(THEFT_DIR)" || { echo "Failed to fetch theft" >&2; exit 1; }; \
	else \
		echo "[theft] using existing vendored sources"; \
	fi


# Vendored upstream Theft implementation sources
THEFT_UPSTREAM_SRCS := $(wildcard tests/vendor/theft_upstream/src/*.c)
THEFT_UPSTREAM_OBJS := $(THEFT_UPSTREAM_SRCS:.c=.o)

# Ensure object builds wait until directory exists
$(THEFT_UPSTREAM_OBJS): | $(THEFT_DIR)

# Compile upstream Theft sources with warnings suppressed to avoid -Werror failures
tests/vendor/theft_upstream/src/%.o: tests/vendor/theft_upstream/src/%.c
	$(CC) $(CFLAGS) -w -Itests/vendor/theft_upstream/inc -Itests/vendor/theft_upstream/src -c $< -o $@

.PHONY: all clean real-clean theft-fetch test unit_tests unit_tests_asan lint uci_smoke docs docs-clean

all: $(TARGET)

%.o: %.c
	$(CC) $(CFLAGS) -Iinc -c $< -o $@

# Build the pokey chess engine
$(TARGET): $(ENGINE_OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

# Convenience: build+run tests
test: $(TARGET) unit_tests uci_smoke
	sh tests/test_uci_extended.sh
	sh tests/test_perft.sh
	./unit_tests

# Build and run a single test binary. Usage:
#   make run_one TEST=make_unmake
# This compiles tests/run_one.c with RUNNER=run_<TEST>_test and links
# the minimal set of engine/test helpers used by the full `unit_tests`
# binary. The command mirrors the `unit_tests` link but only includes
# the single test to speed up debug cycles.
run_one:
ifndef TEST
	$(error TEST is not set. Example: make run_one TEST=make_unmake)
endif
	$(CC) $(CFLAGS) -Iinc -Itests/vendor -Itests/vendor/theft_upstream/inc -Itests/vendor/theft_upstream/src \
		-DRUNNER=run_$(TEST)_test \
		src/board.c src/board_eval.c src/board_fen.c src/board_move.c src/movegen.c \
		src/search.c src/mcts.c src/search_helpers.c src/uci.c src/log.c src/uci_move.c \
		src/uci_time.c src/uci_position.c tests/vendor/theft_gen.c tests/vendor/theft_repro_hooks.c \
		tests/$(TEST)_test.c tests/run_one.c $(THEFT_UPSTREAM_OBJS) -o run_$(TEST)

# Build a single test runner binary that uses the real UCI implementation
# (do NOT include src/main.c here; tests/test_runner.c provides test `main`).
unit_tests: $(filter-out src/main.o,$(ENGINE_OBJS)) $(UNIT_TEST_SRCS) $(UNIT_RUNNER) $(THEFT_UPSTREAM_OBJS)
	$(CC) $(CFLAGS) -Iinc -Itests/vendor -Itests/vendor/theft_upstream/inc -Itests/vendor/theft_upstream/src -o $@ src/board.c src/board_eval.c src/board_fen.c src/board_move.c src/movegen.c src/search.c src/mcts.c src/search_helpers.c src/uci.c src/log.c src/uci_move.c src/uci_time.c src/uci_position.c tests/vendor/theft_gen.c tests/vendor/theft_repro_hooks.c $(THEFT_UPSTREAM_OBJS) $(UNIT_TEST_SRCS) $(UNIT_RUNNER)

# ASAN-enabled test build
unit_tests_asan: CFLAGS += -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
unit_tests_asan: clean $(THEFT_UPSTREAM_OBJS)
	$(CC) $(CFLAGS) -Iinc -Itests/vendor -Itests/vendor/theft_upstream/inc -Itests/vendor/theft_upstream/src -o unit_tests_asan src/board.c src/board_eval.c src/board_fen.c src/board_move.c src/movegen.c src/search.c src/mcts.c src/search_helpers.c src/uci.c src/log.c src/uci_move.c src/uci_time.c src/uci_position.c tests/vendor/theft_gen.c tests/vendor/theft_repro_hooks.c $(THEFT_UPSTREAM_OBJS) $(UNIT_TEST_SRCS) $(UNIT_RUNNER)

uci_smoke: $(TARGET)
	sh tests/test_uci.sh

docs:
	@command -v doxygen >/dev/null 2>&1 || (echo "doxygen not found; please install doxygen" && exit 1)
	doxygen Doxyfile

clean:
	rm -rf $(ENGINE_OBJS) unit_tests unit_tests_asan unit_tests_asan.dSYM

docs-clean:
	rm -rf docs/doxygen

theft-clean:
	rm -fr $(THEFT_UPSTREAM_OBJS)

realclean: clean docs-clean theft-clean
	rm -rf $(TARGET) pokey_engine.log

lint:
	@command -v clang-tidy >/dev/null 2>&1 && \
	(clang-tidy --header-filter='.*' $(ENGINE_SRCS) -- -Iinc || true) || \
	(echo "clang-tidy not found; running clang -fsyntax-only" && \
	$(CC) $(CFLAGS) -Iinc -fsyntax-only $(ENGINE_SRCS) || true)

