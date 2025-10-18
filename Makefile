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

# Extra strict warnings that are useful in CI but can be noisy locally.
# Enable by calling `make CI_STRICT=1 unit_tests` (or set CI_STRICT=1 in CI).
STRICT_WARN_FLAGS := \
	-Wsign-compare \
	-Wconversion

# Default CFLAGS use the grouped warning flags.
CFLAGS := $(WARN_FLAGS) \
	-std=c23 -O2 -fno-common \
	-fstack-protector-strong

ifeq ($(CI_STRICT),1)
CFLAGS += $(STRICT_WARN_FLAGS)
endif

# Debug/sanitizer flags for local development; use via a dedicated target
# or by running `make unit_tests_asan` which already exists. Kept here for
# convenience.
DEBUG_CFLAGS := $(WARN_FLAGS) \
	-std=c23 -g -O0 -DDEBUG \
	-fsanitize=address,undefined \
	-fsanitize=thread \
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
	src/search_ordering.c \
	src/transposition.c \
	src/mcts.c \
	src/book.c \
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
	tests/mcts_deadline_test.c \
	tests/material_balance_test.c \
	tests/order_moves_test.c \
	tests/phase_aware_scoring_test.c \
	tests/phase_helpers_test.c \
	tests/phase_thresholds_test.c \
	tests/ponder_test.c \
	tests/integration_ponder_test.c \
	tests/book_test.c \
	tests/transposition_test.c

UNIT_RUNNER := tests/test_runner.c

# Vendored upstream Theft implementation sources
THEFT_UPSTREAM_SRCS := $(wildcard tests/vendor/theft_upstream/src/*.c)
THEFT_UPSTREAM_OBJS := $(THEFT_UPSTREAM_SRCS:.c=.o)

# Compile upstream Theft sources with warnings suppressed to avoid -Werror failures
tests/vendor/theft_upstream/src/%.o: tests/vendor/theft_upstream/src/%.c
	$(CC) $(CFLAGS) -w -Itests/vendor/theft_upstream/inc \
	-Itests/vendor/theft_upstream/src -c $< -o $@

.PHONY: all clean real-clean test unit_tests unit_tests_asan lint lint_file uci_smoke docs docs-clean debug clang-format pkg pkg-clean pkg-sign

all: $(TARGET)

%.o: %.c
	$(CC) $(CFLAGS) -Iinc -c $< -o $@

# Build the pokey chess engine
$(TARGET): $(ENGINE_OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

# Build a debug-friendly engine (symbols, no optimizations). Cleans first to 
# avoid mixing objects.
debug: clean $(TARGET)
debug: CFLAGS := $(filter-out -O%,$(CFLAGS))
debug: CFLAGS += -g -O0 -DDEBUG

# Convenience: build+run tests
test: $(TARGET) unit_tests
	./unit_tests

test_asan: unit_tests_asan
	./unit_tests_asan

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
	$(CC) $(CFLAGS) -Iinc -Itests/vendor -Itests/vendor/theft_upstream/inc \
		-Itests/vendor/theft_upstream/src -DRUNNER=run_$(TEST)_test \
		src/board.c src/board_eval.c src/board_fen.c src/board_move.c src/movegen.c \
		src/search.c src/search_ordering.c src/transposition.c src/mcts.c src/book.c \
		src/search_helpers.c src/uci.c src/log.c src/uci_move.c src/uci_time.c \
		src/uci_position.c tests/vendor/theft_gen.c tests/vendor/theft_repro_hooks.c \
		tests/$(TEST)_test.c tests/run_one.c $(THEFT_UPSTREAM_OBJS) -o run_$(TEST)

# Build a single test runner binary that uses the real UCI implementation
# (do NOT include src/main.c here; tests/test_runner.c provides test `main`).
unit_tests: $(filter-out src/main.o,$(ENGINE_OBJS)) $(UNIT_TEST_SRCS) $(UNIT_RUNNER) $(THEFT_UPSTREAM_OBJS)
	$(CC) $(CFLAGS) -Iinc -Itests/vendor -Itests/vendor/theft_upstream/inc \
	-Itests/vendor/theft_upstream/src -o $@ src/board.c src/board_eval.c \
	src/board_fen.c src/board_move.c src/movegen.c src/search.c src/search_ordering.c \
	src/transposition.c src/mcts.c src/book.c src/search_helpers.c src/uci.c src/log.c \
	src/uci_move.c src/uci_time.c src/uci_position.c tests/vendor/theft_gen.c \
	tests/vendor/theft_repro_hooks.c \
	$(THEFT_UPSTREAM_OBJS) $(UNIT_TEST_SRCS) $(UNIT_RUNNER)

# ASAN-enabled test build
unit_tests_asan: CFLAGS += -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
unit_tests_asan: clean $(THEFT_UPSTREAM_OBJS)
	$(CC) $(CFLAGS) -Iinc -Itests/vendor -Itests/vendor/theft_upstream/inc \
	-Itests/vendor/theft_upstream/src -o unit_tests_asan src/board.c \
	src/board_eval.c src/board_fen.c src/board_move.c src/movegen.c \
	src/search.c src/search_ordering.c src/transposition.c src/mcts.c src/search_helpers.c src/uci.c src/log.c \
	src/uci_move.c src/uci_time.c src/uci_position.c src/book.c tests/vendor/theft_gen.c \
	tests/vendor/theft_repro_hooks.c $(THEFT_UPSTREAM_OBJS) $(UNIT_TEST_SRCS) \
	$(UNIT_RUNNER)

test_uci: $(TARGET)
	sh tests/test_uci.sh
	sh tests/test_uci_extended.sh
	sh tests/test_perft.sh

docs:
	@command -v doxygen >/dev/null 2>&1 || (echo "doxygen not found; please install doxygen" && exit 1)
	doxygen Doxyfile

clean:
	rm -rf $(ENGINE_OBJS) unit_tests unit_tests_asan unit_tests_asan.dSYM

docs-clean:
	rm -rf docs/doxygen

theft-clean:
	rm -fr $(THEFT_UPSTREAM_OBJS)

clobber: clean docs-clean theft-clean pkg-clean
	@echo "==> Cleanning all project files from the workspace..."
	rm -rf $(TARGET) pokey_engine.log

lint:
	@echo "==> Running lintting on all source files..."
	@command -v clang-tidy >/dev/null 2>&1 && \
	(clang-tidy --header-filter='.*' $(ENGINE_SRCS) -- -Iinc || true) || \
	(echo "clang-tidy not found; running clang -fsyntax-only" && \
	$(CC) $(CFLAGS) -Iinc -fsyntax-only $(ENGINE_SRCS) || true)

# Lint a single file with clang-tidy for focused diagnostics.
# Usage: make lint_file FILE=src/search.c
lint_file:
	@echo "==> Running lintting on $(FILE) source file..."
	@command -v clang-tidy >/dev/null 2>&1 && \
	( test -n "$(FILE)" || { echo "FILE is not set. Example: make lint_file FILE=src/search.c"; exit 1; } ; \
	  clang-tidy --header-filter='.*' $(FILE) -- -Iinc || true ) || \
		( echo "clang-tidy not found; cannot lint single file" ; exit 1 )

clang-format:
	@echo "==> Running clang-format on all source files..."
	@clang-format -i -style=file $(ENGINE_SRCS) $(UNIT_TEST_SRCS) $(THEFT_UPSTREAM_SRCS)
	@echo "Formatting complete."

# -----------------------------
# macOS package build targets
# -----------------------------

# Package metadata (override on the command line if desired):
#   make pkg PKG_ID=com.yourorg.pokey PKG_VERSION=1.2.3
PKG_ID       ?= org.merrypranksters.pokey
PKG_VERSION  ?= 0.1.0
PKG_NAME     := $(TARGET)-$(PKG_VERSION)
PKGROOT      := packaging/macos/pkgroot
SCRIPTS_DIR  := packaging/macos/Scripts
DIST_DIR     := dist
PKGOUT       := $(DIST_DIR)/$(PKG_NAME).pkg

# Build a distributable macOS .pkg using pkgbuild.
pkg: $(TARGET)
	@command -v pkgbuild >/dev/null 2>&1 || { echo "pkgbuild not found (install Xcode Command Line Tools)" ; exit 1; }
	@echo "==> Staging payload under $(PKGROOT)"
	@if [ -d "$(PKGROOT)" ]; then /bin/rm -rf $(PKGROOT) || true; fi
	@if [ -d "$(DIST_DIR)" ]; then /bin/rm -rf $(DIST_DIR) || true; fi
	/bin/mkdir -p $(PKGROOT)/usr/local/pokey $(DIST_DIR)
	/usr/bin/install -m 755 ./$(TARGET) $(PKGROOT)/usr/local/pokey/$(TARGET)
	/usr/bin/install -m 755 ./$(TARGET).book $(PKGROOT)/usr/local/pokey/$(TARGET).book
	@if [ -d "$(SCRIPTS_DIR)" ]; then chmod +x $(SCRIPTS_DIR)/* 2>/dev/null || true; fi
	@echo "==> Building package $(PKGOUT) (id=$(PKG_ID) version=$(PKG_VERSION))"
	/usr/bin/pkgbuild \
		--root $(PKGROOT) \
		--identifier $(PKG_ID) \
		--version $(PKG_VERSION) \
		--install-location / \
		--ownership recommended \
		--scripts $(SCRIPTS_DIR) \
		$(PKGOUT)
	@echo "==> Package created: $(PKGOUT)"

# Optionally sign the package. Usage:
#   make pkg-sign SIGN_ID="Developer ID Installer: Your Name (TEAMID)"
pkg-sign: pkg
	@test -n "$(SIGN_ID)" || { echo "SIGN_ID is not set. Example: make pkg-sign SIGN_ID=\"Developer ID Installer: Your Name (TEAMID)\"" ; exit 1; }
	@command -v productsign >/dev/null 2>&1 || { echo "productsign not found (install Xcode Command Line Tools)" ; exit 1; }
	@echo "==> Signing $(PKGOUT) with '$(SIGN_ID)'"
	productsign --sign "$(SIGN_ID)" $(PKGOUT) $(PKGOUT:.pkg=-signed.pkg)
	@echo "==> Signed package: $(PKGOUT:.pkg=-signed.pkg)"
	@pkgutil --check-signature $(PKGOUT:.pkg=-signed.pkg) || true

# Clean packaging artifacts
pkg-clean:
	rm -rf $(PKGROOT) $(DIST_DIR)
	@echo "Packaging artifacts removed."
