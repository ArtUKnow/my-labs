#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
mode=${1:-results}
case "$mode" in
    results|evaluate) ;;
    *) printf '%s\n' 'Запуск: sh/lab04.sh [results | evaluate]' >&2; exit 2 ;;
esac
title '4. Стемминг'
run make -j4
mkdir -p build/lab04
title 'Преобразование словоформ'
printf "\n$ printf '%%s\\n' run running study studies hope hoping ракеты ракетами | ./build/ir stem\n"
printf '%s\n' run running study studies hope hoping ракеты ракетами | ./build/ir stem
test_result test-stemmer build/lab04/tests.txt
if [ "$mode" = evaluate ]; then
    run ./validation/evaluate_stemming.sh
    title 'Метрики повторного эксперимента'
    for normalization in raw stem lemma; do
        printf '\n%s\n' "$normalization"
        run sed -n 's/.*"query_count"/"query_count"/p' "lab04_stemmer/results/evaluation_$normalization.json"
    done
else
    title 'Сохранённая оценка на полном корпусе'
    run cat lab04_stemmer/results/quality.json
    printf '\nПовторить построение трёх индексов и оценку: ./sh/lab04.sh evaluate\n'
fi
