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
explain 7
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
title 'Как слово представлено в обратном индексе'
term=${preset_term:-matter}
printf '\n  $ ./build/ir postings %s %s\n' "$index" "$term"
./build/ir postings "$index" "$term" > build/lab07/postings.txt
text_box 'Терм и список документов' build/lab07/postings.txt
printf '\n  $ wc -c %s/dictionary.bin %s/postings.bin %s/documents.bin %s/meta.bin\n' "$index" "$index" "$index" "$index"
panel_begin 'Файлы индекса'
total_bytes=0
for file in dictionary.bin postings.bin documents.bin meta.bin; do
    bytes=$(wc -c < "$index/$file" | tr -d ' ')
    box_row "$file" "$bytes байт"
    total_bytes=$((total_bytes + bytes))
done
border '├' '┤'
box_row 'Всего' "$total_bytes байт"
panel_end
test_result test-index build/lab07/tests.txt
printf '\nПостроить отдельный индекс: ./sh/lab07.sh build 100\n'
finish 'Индекс прочитан; терм и список документов показаны.'
