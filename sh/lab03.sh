#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
count=${1:-0}
check_count "$count"
title '3. Токенизация'
prepare
mkdir -p build/lab03
title 'Строка и полученные токены'
printf '%s\n' "" "Вход: Dark matter, СОЮЗ-2 3.14!" "Команда: printf '%s\n' 'Dark matter, СОЮЗ-2 3.14!' | ./build/ir tokenize" 'Токены:'
printf '%s\n' 'Dark matter, СОЮЗ-2 3.14!' | ./build/ir tokenize
test_result test-tokenizer build/lab03/tests.txt
title 'Число токенов, средняя длина, время и скорость'
run ./build/ir text-stats "$corpus" build/lab03/stats.json "$count"
show_number build/lab03/stats.json documents 'Обработано статей'
show_number build/lab03/stats.json tokens 'Получено токенов'
show_number build/lab03/stats.json avg_token_length 'Средняя длина токена' ' символа'
show_number build/lab03/stats.json time_seconds 'Время токенизации' ' с'
show_number build/lab03/stats.json kb_per_second 'Скорость' ' КиБ/с'
