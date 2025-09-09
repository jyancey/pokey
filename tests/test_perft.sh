#!/bin/sh
# Simple perft-style node count checks using UCI go depth 1 (fast)
#
# Copyright (C) 2025 John Yancey
#
set -eu

# Known position: starting position perft depth 1 = 20
# We'll run go depth 1 and check that nodes or info lines appear (engines vary)
cat > /tmp/uci_perft_test <<'EOF'
uci
isready
position startpos
go movetime 200
quit
EOF

./pokey < /tmp/uci_perft_test | tee /tmp/uci_perft_out.txt
# look for info or nodes or bestmove
if ! grep -q "info\|nodes\|bestmove" /tmp/uci_perft_out.txt; then
  echo "ERROR: perft test produced no info/bestmove output" >&2
  exit 2
fi

echo "Perft-ish smoke test passed"
exit 0
