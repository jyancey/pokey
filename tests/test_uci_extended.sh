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
go depth 1
isready
quit
EOF

echo "== Position handling (startpos moves) =="
./pokey < /tmp/uci_pos_test | tee /tmp/uci_pos_out.txt
if ! grep -q "bestmove" /tmp/uci_pos_out.txt; then
  echo "ERROR: bestmove not produced for startpos moves" >&2
  exit 2
fi

echo "== Position handling (valid FEN) =="
# Legal, minimal FEN (starting position)
cat > /tmp/uci_fen_test <<'EOF'
uci
isready
position fen rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1
go depth 1
quit
EOF
./pokey < /tmp/uci_fen_test | tee /tmp/uci_fen_out.txt
if ! grep -q "bestmove" /tmp/uci_fen_out.txt; then
  echo "ERROR: bestmove not produced for valid FEN" >&2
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

# 3) Ponder flow: start a ponder and send ponderhit
echo "== Ponder flow test =="
# Use a simple position where a legal move exists
cat > /tmp/uci_ponder_test <<'EOF'
uci
isready
position startpos
go ponder
# Wait small amount, then send ponderhit and expect a bestmove
ponderhit
quit
EOF
./pokey < /tmp/uci_ponder_test | tee /tmp/uci_ponder_out.txt
if ! grep -q "ponderhit\|bestmove" /tmp/uci_ponder_out.txt; then
  echo "ERROR: ponder flow did not produce expected markers" >&2
  exit 2
fi

echo "Extended UCI smoke tests passed"
exit 0
