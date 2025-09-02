#!/usr/bin/env zsh
# Emulate a GUI talking to the engine (useful if you want to reproduce the GUI steps
# without launching Pawn Appetit). Writes raw engine output to /tmp/pokey_reproducer.out.

OUT="/tmp/pokey_reproducer.out"
: >"$OUT"

# Feed a standard UCI sequence and save engine stdout
./pokey <<'EOF' >"$OUT" 2>&1
uci
isready
ucinewgame
position startpos moves e2e4
go movetime 200
quit
EOF

echo "Wrote engine output to $OUT"
echo "Head of output (text):"
sed -n '1,120p' "$OUT"
echo
echo "Hex dump of the first 200 bytes:"
hexdump -C "$OUT" | sed -n '1,40p'
