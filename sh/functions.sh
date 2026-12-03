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

number() {
    awk -v key="$2" '
        index($0, "\"" key "\"") {
            value = $0
            sub("^.*\"" key "\"[[:space:]]*:[[:space:]]*", "", value)
            sub("[,}].*$", "", value)
            gsub("[[:space:]]", "", value)
            if (value !~ /^-?[0-9]+([.][0-9]+)?([eE][+-]?[0-9]+)?$/) exit 1
            print value
            found = 1
            exit
        }
        END { if (!found) exit 1 }
    ' "$1"
}

show_number() {
    number_value=$(number "$1" "$2")
    printf '%s: %s%s\n' "$3" "$number_value" "${4:-}"
}
