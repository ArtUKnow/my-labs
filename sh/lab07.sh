#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
mode=${1:-results}
case "$mode" in
    results) ;;
    build) count=${2:-0}; check_count "$count" ;;
    *) printf '%s\n' 'Запуск: sh/lab07.sh [results | build КОЛИЧЕСТВО]' >&2; exit 2 ;;
esac
title '7. Булев индекс'
prepare_index
mkdir -p build/lab07
if [ "$mode" = build ]; then
    prepare
    index='build/lab07/index'
    run ./build/ir build "$corpus" "$index" stem 5000000 "$count"
fi
title 'Документы, термы, постинги и скорость построения'
show_number "$index/stats.json" documents 'Документов'
show_number "$index/stats.json" terms 'Различных термов'
show_number "$index/stats.json" postings 'Постингов'
show_number "$index/stats.json" time_seconds 'Время построения' ' с'
title 'Как слово представлено в обратном индексе'
run ./build/ir postings "$index" matter
title 'Размеры файлов индекса в байтах'
run wc -c "$index/dictionary.bin" "$index/postings.bin" "$index/documents.bin" "$index/meta.bin"
test_result test-index build/lab07/tests.txt
printf '\nПостроить отдельный индекс: ./sh/lab07.sh build 100\n'
