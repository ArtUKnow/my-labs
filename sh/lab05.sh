#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
count=${1:-0}
check_count "$count"
title '5. Закон Ципфа'
prepare
mkdir -p build/lab05
run ./build/ir zipf "$corpus" build/lab05/zipf.json build/lab05/zipf.svg "$count"
title 'Число слов, частоты и параметры распределения'
run sed -n '1,10p' build/lab05/zipf.json
printf '\nГрафик в логарифмических координатах: %s/build/lab05/zipf.svg\n' "$project"
