#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
if [ "${1:-}" = --menu ] || { [ "$#" -eq 0 ] && [ -t 0 ]; }; then
    choose_preset 8
    if [ "$preset_mode" = cli ]; then set -- cli "$preset_query"; else set -- "$preset_mode"; fi
fi
title '8. Булев поиск'
explain 8
case "${1:-web}" in
    web|serve) code_owner 'lab08_search/server.cpp' 'web::handle_client / web::search' ;;
    *) code_owner 'lab08_search/search.cpp' 'ir_search_main' ;;
esac
prepare_index
result_limit=${preset_limit:-5}
flow_begin 'Путь данных: обработка поискового запроса'
case "${1:-web}" in
    web|serve)
        flow_step 'Форма отправляет запрос на /api/search' 'lab08_search/server.cpp' 'web::handle_client / web::search' "Веб-поиск по индексу: $index"
        ;;
    *)
        flow_step 'Получаем запрос из терминала' 'lab08_search/search.cpp' 'ir_search_main' "Индекс: $index; показываем до $result_limit результатов"
        ;;
esac
flow_step 'Разбираем слова, операторы и скобки' 'lab08_search/query_parser.h' 'read_query_words / Parser' 'Слова нормализуются; выражение задаёт операции над списками ID'
flow_step 'Читаем индекс, вычисляем ответ' 'lab08_search/result_order.h' 'order_results' 'Читаем postings.bin (списки ID документов) и documents.bin (названия и ссылки статей); упорядочиваем найденные статьи'
panel_end
if [ "${1:-web}" = web ]; then
    run ./sh/server.sh start
    run open -a 'Google Chrome' "$project/lab08_search/index.html"
elif [ "${1:-}" = serve ]; then
    run ./build/ir serve --index-dir "$index" --port 8000
elif [ "${1:-}" = --stdin ]; then
    printf '\nВведите запросы, по одному на строке. Завершение: Ctrl+D.\n'
    run ./build/ir search "$index" --limit "$result_limit"
else
    if [ "${1:-}" = cli ]; then shift; fi
    mkdir -p build/lab08
    if [ "$#" -gt 0 ]; then
        printf '%s\n' "$*" > build/lab08/queries.txt
    else
        printf '%s\n' 'dark matter' '(neutrino || quark) mass' 'higgs !boson' '(the || a || and) !(particle || field)' > build/lab08/queries.txt
    fi
    text_box 'Вход: поисковые запросы' build/lab08/queries.txt
    printf '\n$ ./build/ir search %s --limit %s < build/lab08/queries.txt\n' "$index" "$result_limit"
    if ./build/ir search "$index" --limit "$result_limit" < build/lab08/queries.txt > build/lab08/results.txt 2> build/lab08/errors.txt; then
        text_box 'Результат: найденные статьи' build/lab08/results.txt
        flow_begin 'Полученный ответ'
        flow_step 'Результат текущего запроса' 'lab08_search/search.cpp' 'ir_search_main' "$(flow_preview build/lab08/results.txt)"
        panel_end
    else
        cat build/lab08/errors.txt >&2
        exit 1
    fi
    awk '
        /"query":/ { query=$0; sub(/^[[:space:]]*"query": "/,"",query); sub(/",?$/,"",query) }
        /"documents":/ { documents=$0; sub(/^.*: /,"",documents); sub(/,$/,"",documents) }
        /"median_ms":/ { time=$0; sub(/^.*: /,"",time); sub(/,$/,"",time); printf "%s\n  Документов: %s; медиана: %s мс\n",query,documents,time }
    ' lab08_search/results/benchmark.json > build/lab08/timing.txt
    text_box 'Измерения на полном индексе' build/lab08/timing.txt
    printf '\nСвои запросы: ./sh/lab08.sh --stdin\nФорма поиска в Chrome: ./sh/lab08.sh\n'
fi
