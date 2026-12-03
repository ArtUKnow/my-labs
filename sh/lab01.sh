#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
count=${1:-0}
check_count "$count"
title '1. Корпус'
prepare
mkdir -p build/lab01
run ./build/ir corpus-stats "$corpus" build/lab01/stats.json "$count"
title 'Размер и состав корпуса'
show_number build/lab01/stats.json documents 'Статей'
show_number build/lab01/stats.json raw_bytes 'Объём оригиналов' ' байт'
show_number build/lab01/stats.json text_bytes 'Выделенный текст' ' байт'
show_number build/lab01/stats.json words 'Слов'
show_number build/lab01/stats.json avg_text_bytes 'Средний текст статьи' ' байт'
show_number build/lab01/stats.json avg_words 'Среднее число слов в статье'
title 'Выделение текста из исходного XML'
run make build/extract_text
run ./build/extract_text lab01_corpus/data/raw_samples/1723.xml build/lab01/article.txt
title 'Фрагмент выделенного текста'
awk '{ for (i=1; i<=NF && words<72; i++) { printf "%s%s", $i, ++words%12 ? " " : "\n" } if (words>=72) exit } END { print "" }' build/lab01/article.txt
