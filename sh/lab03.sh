#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
if [ "${1:-}" = --menu ] || { [ "$#" -eq 0 ] && [ -t 0 ]; }; then
    choose_preset 3
    set -- "$preset_count"
fi
count=${1:-0}
check_count "$count"
if [ "${2:-}" = --refresh ]; then refresh=yes; fi
title '3. Токенизация'
code_owner 'lab03_tokenizer/token_rules.cpp' 'ir_tokenize'
flow_begin 'Путь данных'
flow_step 'Текст → vector<char>' 'lab03_tokenizer/tokenizer.cpp' 'ir_tokenizer_main'
flow_step 'Выделение токенов: текущий токен тоже vector<char>' 'lab03_tokenizer/token_rules.cpp' 'ir_tokenize'
flow_step 'Выдача токенов через callback' 'lab03_tokenizer/token_rules.cpp' 'ir_tokenize'
prepare
mkdir -p build/lab03
input_text=${preset_text:-'Dark matter, СОЮЗ-2 3.14!'}
panel_begin 'Вход'
box_row "$input_text"
panel_end
quoted_text=$(printf '%s' "$input_text" | sed "s/'/'\\\\''/g")
printf '\n  $ %s\n' "printf '%s\n' '$quoted_text' | ./build/ir tokenize"
printf '%s\n' "$input_text" | ./build/ir tokenize > build/lab03/tokens.txt
text_box 'Результат: токены' build/lab03/tokens.txt
test_result test-tokenizer build/lab03/tests.txt
cached_corpus token-stats 'build/lab03/stats.json' ./build/ir text-stats "$corpus" build/lab03/stats.json "$count"
panel_begin 'Измерения токенизации'
show_number build/lab03/stats.json documents 'Обработано статей'
show_number build/lab03/stats.json tokens 'Получено токенов'
show_number build/lab03/stats.json avg_token_length 'Средняя длина токена' ' символа'
show_number build/lab03/stats.json time_seconds 'Время токенизации' ' с'
show_number build/lab03/stats.json kb_per_second 'Скорость' ' КиБ/с'
panel_end
console_graph time build/lab03/stats.json
