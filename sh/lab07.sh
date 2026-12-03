#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
if [ "${1:-}" = --menu ] || { [ "$#" -eq 0 ] && [ -t 0 ]; }; then
    choose_preset 7
    set -- "$preset_mode" "$preset_count"
fi
mode=${1:-results}
case "$mode" in
    results) ;;
    build) count=${2:-0}; check_count "$count" ;;
    *) printf '%s\n' 'Запуск: sh/lab07.sh [results | build КОЛИЧЕСТВО]' >&2; exit 2 ;;
esac
title '7. Булев индекс'
if [ "${3:-}" = --refresh ]; then refresh=yes; fi
if [ "$mode" = build ]; then
    code_owner 'lab07_index/index.cpp' 'ir_index_main'
else
    code_owner 'lab07_index/postings.cpp' 'ir_postings_main'
fi
flow_begin 'Путь данных'
if [ "$mode" = build ]; then
    flow_step 'Статьи из MongoDB' 'common/mongo_corpus.cpp' 'IrMongoCorpus::next'
    flow_step 'Блоки → слияние → бинарный индекс' 'lab07_index/block_builder.h' 'write_block / merge_blocks'
else
    flow_step 'Готовый индекс' 'lab07_index/index_reader.h' 'Index::Index'
fi
flow_step 'Терм → список ID документов' 'lab07_index/postings.cpp' 'ir_postings_main'
flow_step 'Статьи и цитаты из MongoDB' 'lab07_index/quoted_fragment.h' 'show_fragment'
prepare_index
mkdir -p build/lab07
if [ "$mode" = build ]; then
    prepare
    index='build/lab07/index'
    cached_corpus index "${index}/dictionary.bin ${index}/postings.bin ${index}/documents.bin ${index}/meta.bin ${index}/stats.json" ./build/ir build "$corpus" "$index" stem 5000000 "$count"
fi
panel_begin 'Построенный индекс'
show_number "$index/stats.json" documents 'Документов'
show_number "$index/stats.json" terms 'Различных термов'
show_number "$index/stats.json" postings 'Постингов'
show_number "$index/stats.json" time_seconds 'Время построения' ' с'
show_number "$index/stats.json" kilobytes_per_second 'Скорость построения' ' КиБ/с'
panel_end
term=${preset_term:-matter}
printf '\n  $ ./build/ir postings %s %s --quotes %s\n' "$index" "$term" "$corpus"
./build/ir postings "$index" "$term" --quotes "$corpus" > build/lab07/postings.txt
text_box 'Документы с выбранным термом' build/lab07/postings.txt
printf '\n  $ wc -c %s/dictionary.bin %s/postings.bin %s/documents.bin %s/meta.bin\n' "$index" "$index" "$index" "$index"
panel_begin 'Файлы индекса'
total_bytes=0
for file in dictionary.bin postings.bin documents.bin meta.bin; do
    bytes=$(wc -c < "$index/$file" | tr -d ' ')
    case "$file" in
        dictionary.bin) description='термы и адреса списков ID' ;;
        postings.bin) description='списки ID документов' ;;
        documents.bin) description='названия и ссылки статей' ;;
        meta.bin) description='параметры индекса' ;;
    esac
    box_row "$file ($description)" "$bytes байт"
    total_bytes=$((total_bytes + bytes))
done
border '├' '┤'
box_row 'Всего' "$total_bytes байт"
panel_end
test_result test-index build/lab07/tests.txt
printf '\nПостроить отдельный индекс: ./sh/lab07.sh build 100\n'
