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
explain 3
code_owner 'lab03_tokenizer/token_rules.cpp' 'ir_tokenize'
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

flow_begin 'Путь данных: введённый текст'
flow_step 'Берём текст примера' 'lab03_tokenizer/tokenizer.cpp' 'ir_tokenizer_main' "$input_text"
flow_step 'Читаем vector<char>, выделяем слова' 'lab03_tokenizer/token_rules.cpp' 'ir_tokenize' 'Текущий токен: vector<char>; выдача токенов через callback'
flow_step 'Получаем токены' 'lab03_tokenizer/token_rules.cpp' 'ir_tokenize' "$(flow_preview build/lab03/tokens.txt)"
panel_end
flow_begin 'Путь данных: статистика корпуса'
flow_step 'Читаем тексты статей' 'common/mongo_corpus.cpp' 'ir_article_text' "MongoDB: $corpus; статей: $(number build/lab03/stats.json documents)"
flow_step 'Токенизируем и измеряем' 'lab03_tokenizer/token_rules.cpp' 'ir_tokenize' "Токенов: $(number build/lab03/stats.json tokens); измерения: build/lab03/stats.json"
panel_end
