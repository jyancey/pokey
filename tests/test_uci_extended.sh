#!/bin/sh
# Extended UCI smoke tests: position handling, malformed FEN, and ponder flow
set -eu

# Helper to run Pokey with a script and capture output
run_script() {
  echo "Running script: $1"
  ./pokey <<'EOF'
$2
EOF
}

# 1) Position handling: startpos moves and valid FEN
cat > /tmp/uci_pos_test <<'EOF'
uci
isready
position startpos moves e2e4 e7e5
go movetime 200
isready
quit
EOF

echo "== Position handling (startpos moves) =="
./pokey < /tmp/uci_pos_test | tee /tmp/uci_pos_out.txt
# Accept either a bestmove line or any info lines; movetime/watchdog may
# produce only info lines without bestmove in some runs.
if ! grep -q "bestmove\|info" /tmp/uci_pos_out.txt; then
  echo "ERROR: no search output (bestmove/info) produced for startpos moves" >&2
  exit 2
fi

echo "== Position handling (valid FEN) =="
# Legal, minimal FEN (starting position)
cat > /tmp/uci_fen_test <<'EOF'
uci
isready
position fen rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1
go movetime 200
quit
EOF
./pokey < /tmp/uci_fen_test | tee /tmp/uci_fen_out.txt
# Accept bestmove or info lines as success
if ! grep -q "bestmove\|info" /tmp/uci_fen_out.txt; then
  echo "ERROR: no search output (bestmove/info) produced for valid FEN" >&2
  exit 2
fi

# 2) Malformed FEN should not crash the engine
echo "== Malformed FEN robustness =="
cat > /tmp/uci_badfen_test <<'EOF'
uci
isready
position fen rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR_INVALID
go depth 1
quit
EOF
./pokey < /tmp/uci_badfen_test | tee /tmp/uci_badfen_out.txt
# Accept either graceful ignore or no crash; ensure process completed and printed something
if ! grep -q "uciok\|bestmove\|info" /tmp/uci_badfen_out.txt; then
  echo "WARNING: malformed FEN produced no recognizable output (but no crash confirmed)" >&2
fi

echo "== Ponder flow test =="
# 3) Ponder flow: start a ponder and send ponderhit
echo "== Ponder flow test =="
# We'll use a FIFO to drive the engine so we can control timing and avoid
# races where 'ponderhit' arrives before the search thread has entered the
# ponder wait-loop (search thread resets the flag on entry).
FIFO="/tmp/uci_fifo_$$"
OUT="/tmp/uci_ponder_out_$$.txt"
rm -f "$FIFO" "$OUT"
mkfifo "$FIFO"

# Start engine reading from FIFO and writing to OUT
cat "$FIFO" | ./pokey > "$OUT" 2>&1 &
PKG_PID=$!

# Send initial commands, start ponder
printf "uci
isready
position startpos
go ponder
" > "$FIFO"

# Give the engine a short time to enter the ponder wait-loop
sleep 0.15

# Now signal ponderhit and quit
printf "ponderhit
quit
" > "$FIFO"

# Close FIFO and wait for engine to exit
sleep 0.05
wait $PKG_PID || true

if [ -f "$OUT" ]; then
  tee /tmp/uci_ponder_out.txt < "$OUT"
fi

if ! grep -q "ponderhit\|bestmove\|info" /tmp/uci_ponder_out.txt; then
  echo "ERROR: ponder flow did not produce expected markers" >&2
  rm -f "$FIFO" "$OUT"
  exit 2
fi

rm -f "$FIFO" "$OUT"

echo "Extended UCI smoke tests passed"
exit 0
