#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
if [ "${1:-}" = --menu ] || { [ "$#" -eq 0 ] && [ -t 0 ]; }; then
    choose_preset 8
    if [ "$preset_mode" = cli ]; then set -- cli "$preset_query"; else set -- "$preset_mode"; fi
fi
title '8. Булев поиск'
explain 8
prepare_index
result_limit=${preset_limit:-5}
if [ "${1:-web}" = web ]; then
    address='http://127.0.0.1:8000'
    if curl --noproxy '*' -fsS "$address/api/health" 2>/dev/null | grep -q '"interface":"search"'; then
        run open -a 'Google Chrome' "$project/lab08_search/index.html"
        exit 0
    fi
    printf '\n$ ./build/ir serve --index-dir %s --port 8000\n' "$index"
    ./build/ir serve --index-dir "$index" --port 8000 &
    server=$!
    trap 'kill "$server" 2>/dev/null || true' EXIT HUP INT TERM
    attempt=0
    while [ "$attempt" -lt 50 ]; do
        if curl --noproxy '*' -fsS "$address/api/health" 2>/dev/null | grep -q '"interface":"search"'; then
            run open -a 'Google Chrome' "$project/lab08_search/index.html"
            printf '\nПоиск открыт в Chrome. Для остановки сервера: Ctrl+C.\n'
            wait "$server"
            exit 0
        fi
        if ! kill -0 "$server" 2>/dev/null; then
            wait "$server"
            exit 1
        fi
        attempt=$((attempt + 1))
        sleep 0.1
    done
    printf '%s\n' 'Сервер не запустился. Проверьте сообщения выше.' >&2
    exit 1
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
    finish 'Запросы выполнены; найденные статьи показаны.'
    printf '\nСвои запросы: ./sh/lab08.sh --stdin\nФорма поиска в Chrome: ./sh/lab08.sh\n'
fi
