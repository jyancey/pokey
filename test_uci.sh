#!/bin/sh
# Quick UCI smoke test for Pokey
./pokey <<'EOF'
uci
setoption name Hash value 32
setoption name Threads value 2
isready
position startpos
go depth 3
stop
quit
EOF
