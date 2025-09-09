#!/bin/sh
# External ponder smoke test with FIFO and timeout guard
#
# Copyright (C) 2025 John Yancey
#
set -eu

TMPOUT=$(mktemp /tmp/pokey_ponder_out.XXXXXX)
FIFO=/tmp/pokey_ponder_fifo_$$
trap 'rm -f "$TMPOUT" "$FIFO"' EXIT INT TERM

rm -f "$FIFO"
mkfifo "$FIFO"

# Start engine reading from FIFO; write output to TMPOUT
./pokey < "$FIFO" > "$TMPOUT" 2>&1 &
PKG_PID=$!

# Send initial commands (uci/isready/position/go ponder)
printf "uci
isready
position startpos
go ponder
" > "$FIFO"

# Give the engine a short time to enter ponder wait
SLEEP_SEC=1
sleep $SLEEP_SEC

# Now signal ponderhit and quit using the same FIFO (same engine process)
printf "ponderhit
quit
" > "$FIFO"

# Wait up to TIMEOUT seconds for engine to exit
TIMEOUT=5
tries=0
MAX_TRIES=$((TIMEOUT * 10))
while kill -0 "$PKG_PID" 2>/dev/null && [ $tries -lt $MAX_TRIES ]; do
  sleep 0.1
  tries=$((tries + 1))
done
if kill -0 "$PKG_PID" 2>/dev/null; then
  kill -TERM "$PKG_PID" 2>/dev/null || true
  sleep 0.2
  kill -KILL "$PKG_PID" 2>/dev/null || true
fi

if grep -q "bestmove\|ponderhit\|Ponderhit received\|Search thread best move" "$TMPOUT" 2>/dev/null; then
  echo "PASS: external ponder test produced expected markers"
  exit 0
else
  echo "ERROR: external ponder test did not show expected markers" >&2
  echo "--- output ---"
  sed -n '1,200p' "$TMPOUT" >&2 || true
  exit 2
fi
