#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
count=${1:-0}
check_count "$count"
title '3. Токенизация'
prepare
mkdir -p build/lab03
panel_begin 'Вход'
box_row 'Dark matter, СОЮЗ-2 3.14!'
panel_end
printf '\n  $ %s\n' "printf '%s\n' 'Dark matter, СОЮЗ-2 3.14!' | ./build/ir tokenize"
printf '%s\n' 'Dark matter, СОЮЗ-2 3.14!' | ./build/ir tokenize > build/lab03/tokens.txt
text_box 'Результат: токены' build/lab03/tokens.txt
test_result test-tokenizer build/lab03/tests.txt
run ./build/ir text-stats "$corpus" build/lab03/stats.json "$count"
panel_begin 'Измерения токенизации'
show_number build/lab03/stats.json documents 'Обработано статей'
show_number build/lab03/stats.json tokens 'Получено токенов'
show_number build/lab03/stats.json avg_token_length 'Средняя длина токена' ' символа'
show_number build/lab03/stats.json time_seconds 'Время токенизации' ' с'
show_number build/lab03/stats.json kb_per_second 'Скорость' ' КиБ/с'
panel_end
