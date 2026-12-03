#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
count=${1:-0}
check_count "$count"
title '3. Токенизация'
prepare
mkdir -p build/lab03
title 'Строка и полученные токены'
printf "\n$ printf '%%s\\n' 'Dark matter, СОЮЗ-2 3.14!' | ./build/ir tokenize\n"
printf '%s\n' 'Dark matter, СОЮЗ-2 3.14!' | ./build/ir tokenize
test_result test-tokenizer build/lab03/tests.txt
title 'Число токенов, средняя длина, время и скорость'
run ./build/ir text-stats "$corpus" build/lab03/stats.json "$count"
run sed '/"timing_points"/,$d' build/lab03/stats.json
printf '\nПодробные измерения для графика: build/lab03/stats.json, поле timing_points.\n'
