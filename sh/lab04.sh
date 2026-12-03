#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
mode=${1:-results}
case "$mode" in
    results|evaluate) ;;
    *) printf '%s\n' 'Запуск: sh/lab04.sh [results | evaluate]' >&2; exit 2 ;;
esac
title '4. Стемминг'
build_program
mkdir -p build/lab04
printf '%s\n' "Команда для слова: printf '%s\n' СЛОВО | ./build/ir stem"
panel_begin 'Преобразование словоформ'
box_row 'Входное слово' 'Основа'
border '├' '┤'
for word in run running study studies hope hoping ракеты ракетами; do
    stem=$(printf '%s\n' "$word" | ./build/ir stem)
    box_row "$word" "$stem"
done
panel_end
test_result test-stemmer build/lab04/tests.txt
if [ "$mode" = evaluate ]; then
    run ./validation/evaluate_stemming.sh
else
    printf '\nПовторить построение трёх индексов и оценку: ./sh/lab04.sh evaluate\n'
fi
panel_begin 'Качество: одни запросы, один полный корпус'
box_row 'Режим' 'P@5       Recall@5    NDCG@5'
border '├' '┤'
for normalization in raw stem lemma; do
    output="lab04_stemmer/results/evaluation_$normalization.json"
    precision=$(number "$output" avg_precision)
    recall=$(number "$output" avg_recall)
    ndcg=$(number "$output" avg_ndcg)
    box_row "$normalization" "$precision  $recall  $ndcg"
done
panel_end
