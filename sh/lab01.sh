#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
if [ "${1:-}" = --menu ] || { [ "$#" -eq 0 ] && [ -t 0 ]; }; then
    choose_preset 1
    set -- "$preset_count"
fi
count=${1:-0}
check_count "$count"
if [ "${2:-}" = --refresh ]; then refresh=yes; fi
title '1. Корпус'
explain 1
code_owner 'lab01_corpus/statistics.cpp' 'ir_corpus_main'
source_config=${IR_SOURCE_CONFIG:-lab01_corpus/config.yaml}
source_url=$(awk '/^[[:space:]]+url:/ {sub(/^[[:space:]]+url:[[:space:]]*/, ""); sub(/[[:space:]]+$/, ""); quote=substr($0,1,1); if ((quote=="\"" || quote==sprintf("%c",39)) && substr($0,length($0),1)==quote) $0=substr($0,2,length($0)-2); print; found=1; exit} END {if (!found) exit 1}' "$source_config")
case "$source_url" in
    *' '*|*"$(printf '\t')"*) printf '%s\n' 'Ссылка source.url не должна содержать пробелы.' >&2; exit 2 ;;
    http://?*|https://?*) ;;
    *) printf '%s\n' 'В source.url нужна полная ссылка http:// или https://' >&2; exit 2 ;;
esac
panel_begin 'Источник выбранного корпуса'
box_row 'Сайт' "$source_url"
box_row 'Назначение конфига' 'Описание источника сохранённых статей'
panel_end
prepare
mkdir -p build/lab01
cached_corpus corpus-stats 'build/lab01/stats.json' ./build/ir corpus-stats "$corpus" build/lab01/stats.json "$count"
panel_begin 'Размер и состав корпуса'
show_number build/lab01/stats.json documents 'Статей'
show_number build/lab01/stats.json raw_bytes 'Объём оригиналов' ' байт'
show_number build/lab01/stats.json text_bytes 'Выделенный текст' ' байт'
show_number build/lab01/stats.json words 'Слов'
show_number build/lab01/stats.json avg_text_bytes 'Средний текст статьи' ' байт'
show_number build/lab01/stats.json avg_words 'Среднее число слов в статье'
panel_end
title 'Выделение текста из исходного XML'
run make build/extract_text
extraction_version=$(LC_ALL=C shasum -a 256 build/extract_text lab01_corpus/data/raw_samples/1723.xml)
cached_run extraction "$extraction_version" 'build/lab01/article.txt' ./build/extract_text lab01_corpus/data/raw_samples/1723.xml build/lab01/article.txt
awk '{ for (i=1; i<=NF && words<72; i++) { printf "%s%s", $i, ++words%12 ? " " : "\n" } if (words>=72) exit } END { print "" }' build/lab01/article.txt > build/lab01/excerpt.txt
text_box 'Результат: фрагмент выделенного текста' build/lab01/excerpt.txt

flow_begin 'Путь данных: готовый корпус'
flow_step 'Читаем статьи из MongoDB' 'common/mongo_corpus.cpp' 'IrMongoCorpus::next' "База: $corpus; источник корпуса: $source_url"
flow_step 'Считаем объём и число слов' 'lab01_corpus/statistics.cpp' 'ir_corpus_main' "Статей: $(number build/lab01/stats.json documents); слов: $(number build/lab01/stats.json words). Данные: build/lab01/stats.json"
panel_end
flow_begin 'Путь данных: пример выделения текста'
flow_step 'Берём XML одной статьи' 'tools/extract_text.cpp' 'main' 'Вход: lab01_corpus/data/raw_samples/1723.xml'
flow_step 'Выделяем содержимое статьи из XML' 'tools/extract_text.cpp' 'main' 'Выход: build/lab01/article.txt; фрагмент показан выше'
panel_end
