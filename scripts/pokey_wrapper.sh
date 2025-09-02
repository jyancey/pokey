#!/usr/bin/env zsh
# Wrapper to run pokey and capture raw stdout/stderr while forwarding to caller.
# Use process substitution to tee byte-for-byte output into a log while
# preserving pokey's exit code. This avoids fifo ordering issues when the
# caller (e.g., Pawn Appetit) starts the wrapper from a different CWD.

LOG="/tmp/pokey_wrapper.log"
mkdir -p /tmp
: >"$LOG"

# Resolve pokey path relative to the wrapper script directory so the wrapper
# works regardless of the current working directory Pawn Appetit uses.
POKEY_BIN="/Users/john/wrkspc/chess/pokey/pokey"
if [ ! -x "$POKEY_BIN" ]; then
  # Fallback: try to find pokey in PATH
  if command -v pokey >/dev/null 2>&1; then
    POKEY_BIN="$(command -v pokey)"
  else
    echo "pokey binary not found next to wrapper and not in PATH" >&2
    exit 127
  fi
fi

# Run pokey and tee its combined stdout/stderr to the log using process
# substitution so the wrapper works regardless of CWD and preserves pokey's
# exit code in $?.
"$POKEY_BIN" "$@" 2>&1 > >(tee -a "$LOG")
POKEY_RC=$?
exit $POKEY_RC
