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
run cat "$index/stats.json"
title 'Размеры файлов индекса в байтах'
run wc -c "$index/dictionary.bin" "$index/postings.bin" "$index/documents.bin" "$index/meta.bin"
test_result test-index build/lab07/tests.txt
printf '\nПостроить отдельный индекс: ./sh/lab07.sh build 100\n'
