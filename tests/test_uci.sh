#!/bin/sh
# Quick UCI smoke test for Pokey (moved into tests/)
#
# Copyright (C) 2025 John Yancey
#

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
