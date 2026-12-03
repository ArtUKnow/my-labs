#!/bin/sh
set -eu
project=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
cd "$project"
corpus='mongodb://127.0.0.1:27017/mai_labs'
index='lab01_corpus/data/native_index'

title() {
    printf '\n=== %s ===\n' "$1"
}

run() {
    printf '\n$'
    for argument in "$@"; do
        case "$argument" in
            *[!a-zA-Z0-9_./:=,-]*) printf " '%s'" "$(printf '%s' "$argument" | sed "s/'/'\\\\''/g")" ;;
            *) printf ' %s' "$argument" ;;
        esac
    done
    printf '\n'
    "$@"
}

check_count() {
    case "$1" in
        ''|*[!0-9]*) printf '%s\n' 'Количество документов: целое число, 0 — весь корпус.' >&2; exit 2 ;;
    esac
}

prepare() {
    run make -j4
    run ./run.sh prepare > build/prepare.log
    printf 'Каталог MongoDB доступен. Журнал: build/prepare.log\n'
}

prepare_index() {
    run make -j4
    if [ ! -f "$index/meta.bin" ]; then
        run ./run.sh restore-index
    fi
}

test_result() {
    command=$1
    output=$2
    printf '\n$ ./build/ir %s > %s 2>&1\n' "$command" "$output"
    if ./build/ir "$command" > "$output" 2>&1; then
        printf 'Тесты: успешно.\n'
        tail -n 1 "$output"
        printf 'Полный результат: %s\n' "$output"
    else
        cat "$output"
        return 1
    fi
}
