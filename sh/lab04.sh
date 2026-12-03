#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
if [ "${1:-}" = --menu ] || { [ "$#" -eq 0 ] && [ -t 0 ]; }; then
    choose_preset 4
    set -- "$preset_mode"
fi
mode=${1:-results}
case "$mode" in
    results|evaluate) ;;
    *) printf '%s\n' 'Запуск: sh/lab04.sh [results | evaluate]' >&2; exit 2 ;;
esac
title '4. Стемминг'
code_owner 'lab04_stemmer/stemmer.cpp' 'ir_stem'
flow_begin 'Путь данных'
flow_step 'Словоформы' 'lab04_stemmer/stemmer.cpp' 'ir_stem_main'
flow_step 'Английский: Портер; русский: Snowball → основы слов' 'lab04_stemmer/stemmer.cpp' 'ir_stem'
build_program
mkdir -p build/lab04
printf '%s\n' "Команда для слова: printf '%s\n' СЛОВО | ./build/ir stem"
panel_begin 'Преобразование словоформ'
box_row 'Входное слово' 'Основа'
border '├' '┤'
words=${preset_words:-'run running study studies hope hoping ракеты ракетами'}
set -f
for word in $words; do
    stem=$(printf '%s\n' "$word" | ./build/ir stem)
    box_row "$word" "$stem"
done
panel_end
panel_begin 'Лемматизация: словарь WordNet и правила'
box_row 'Словоформа' 'Лемма'
border '├' '┤'
for word in matrices nuclei indices spectra data axes; do
    lemma=$(printf '%s\n' "$word" | ./build/ir lemma)
    box_row "$word" "$lemma"
done
panel_end
printf '\n  Словарь: %s\n' "${IR_LEMMA_DICTIONARY:-lab04_stemmer/lemma_exceptions.txt}"
printf "  \$ printf '%%s\\n' 'matrices' | ./build/ir lemma\n"
test_result test-stemmer build/lab04/tests.txt
if [ "$mode" = evaluate ]; then
    prepare
    corpus_version=$(corpus_signature)
    quality_version="$corpus_version $(LC_ALL=C shasum -a 256 lab04_stemmer/results/queries.tsv lab04_stemmer/results/qrels.tsv validation/evaluate_stemming.sh "${IR_LEMMA_DICTIONARY:-lab04_stemmer/lemma_exceptions.txt}")"
    cached_run quality "$quality_version" 'lab04_stemmer/results/evaluation_raw.json lab04_stemmer/results/evaluation_stem.json lab04_stemmer/results/evaluation_lemma.json lab04_stemmer/results/evaluation_raw_id.json lab04_stemmer/results/evaluation_stem_id.json lab04_stemmer/results/evaluation_lemma_id.json' ./validation/evaluate_stemming.sh
else
    printf '\nПовторить построение трёх индексов и оценку: ./sh/lab04.sh evaluate\n'
fi
panel_begin 'Качество: одни запросы, один полный корпус'
show_number lab04_stemmer/results/evaluation_raw.json query_count 'Запросов в сравнении'
border '├' '┤'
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
