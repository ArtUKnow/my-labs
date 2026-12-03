#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
if [ "${1:-}" = --menu ] || { [ "$#" -eq 0 ] && [ -t 0 ]; }; then
    choose_preset 5
    set -- "$preset_count"
fi
count=${1:-0}
check_count "$count"
case "${2:-}" in
    ''|--no-open|--open) ;;
    --refresh) refresh=yes ;;
    *) printf '%s\n' 'Запуск: sh/lab05.sh [КОЛИЧЕСТВО] [--open]' >&2; exit 2 ;;
esac
title '5. Закон Ципфа'
explain 5
code_owner 'lab05_zipf/zipf.cpp' 'ir_zipf_main'
prepare
mkdir -p build/lab05
cached_corpus zipf 'build/lab05/zipf.json build/lab05/zipf.svg' ./build/ir zipf "$corpus" build/lab05/zipf.json build/lab05/zipf.svg "$count"
panel_begin 'Число слов и частоты'
show_number build/lab05/zipf.json documents 'Обработано статей'
show_number build/lab05/zipf.json total_tokens 'Всего токенов'
show_number build/lab05/zipf.json unique_terms 'Различных слов'
show_number build/lab05/zipf.json hapax_legomena 'Слов с единственным вхождением'
show_number build/lab05/zipf.json time_seconds 'Время подсчёта' ' с'
panel_end
panel_begin 'Самые частые слова'
box_row 'Ранг / слово' 'Число вхождений'
border '├' '┤'
awk '/"top_terms"/ { line=$0; while (match(line, /"term":"[^"]*","freq":[0-9]+/)) { value=substr(line,RSTART,RLENGTH); sub(/^"term": "/,"",value); sub(/^"term":"/,"",value); split(value,parts,/","freq":/); printf "%d. %s\t%s\n", ++rank, parts[1], parts[2]; if (rank==10) exit; line=substr(line,RSTART+RLENGTH) } }' build/lab05/zipf.json > build/lab05/top_words.txt
while IFS="$(printf '\t')" read -r word frequency; do box_row "$word" "$frequency"; done < build/lab05/top_words.txt
panel_end
console_graph zipf build/lab05/zipf.json
printf '\nГрафик в логарифмических координатах: %s/build/lab05/zipf.svg\n' "$project"
if [ "${2:-}" = --open ]; then
    run open -a 'Google Chrome' "$project/build/lab05/zipf.svg"
fi

flow_begin 'Путь данных: закон Ципфа'
flow_step 'Берём тексты из MongoDB' 'common/mongo_corpus.cpp' 'ir_article_text' "Статей: $(number build/lab05/zipf.json documents); база: $corpus"
flow_step 'Выделяем токены' 'lab03_tokenizer/token_rules.cpp' 'ir_tokenize' "Всего токенов: $(number build/lab05/zipf.json total_tokens)"
flow_step 'Считаем частоты и ранги' 'lab05_zipf/zipf.cpp' 'ir_zipf_main' "Разных слов: $(number build/lab05/zipf.json unique_terms); частоты: build/lab05/zipf.json"
flow_step 'Сравниваем частоты с C/r' 'sh/graph.sh' 'gnuplot' 'График по данным zipf.json: обе оси логарифмические; готовый график используется повторно при неизменных данных'
panel_end
