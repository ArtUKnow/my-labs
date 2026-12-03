#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
count=${1:-0}
check_count "$count"
title '1. Корпус'
prepare
mkdir -p build/lab01
run ./build/ir corpus-stats "$corpus" build/lab01/stats.json "$count"
run cat build/lab01/stats.json
title 'Примеры статей'
run ./build/ir catalog "$corpus" 5
