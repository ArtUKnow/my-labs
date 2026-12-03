#!/bin/sh
set -eu
project=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
cd "$project"
corpus=${IR_CORPUS_URI:-mongodb://127.0.0.1:27017/mai_labs}
index='lab01_corpus/data/native_index'
. "$project/sh/presets.sh"
. "$project/sh/cache.sh"
refresh=no
if [ "${1:-}" = --refresh ]; then refresh=yes; shift; fi
panel_width=68
color=''
green=''
red=''
muted=''
reset=''
if [ -t 1 ] && [ "${TERM:-dumb}" != dumb ]; then
    exec 3>&1
    terminal_columns=$(stty size <&3 2>/dev/null | awk '{print $2}')
    exec 3>&-
    case "$terminal_columns" in
        ''|*[!0-9]*) terminal_columns=80 ;;
    esac
    if [ "$terminal_columns" -lt 72 ] && [ "$terminal_columns" -ge 36 ]; then
        panel_width=$((terminal_columns - 6))
    fi
    if [ "${NO_COLOR+x}" != x ]; then
        color=$(printf '\033[1;36m')
        green=$(printf '\033[1;32m')
        red=$(printf '\033[1;31m')
        muted=$(printf '\033[36m')
        reset=$(printf '\033[0m')
    fi
fi

clear_console() {
    if [ -t 1 ] && [ "${TERM:-dumb}" != dumb ]; then
        printf '\033[3J\033[2J\033[H'
    fi
}

clear_console

border() {
    printf '  %s%s' "$color" "$1"
    border_count=0
    while [ "$border_count" -lt "$((panel_width + 2))" ]; do
        printf '─'
        border_count=$((border_count + 1))
    done
    printf '%s%s\n' "$2" "$reset"
}

box_row() {
    IR_LEFT=$1 IR_RIGHT=${2:-} LC_ALL=C awk -v width="$panel_width" '
        function size(text, copy) {
            copy=text
            gsub(/[\200-\277]/, "", copy)
            return length(copy)
        }
        function line(text) {
            printf "  │ %s%*s │\n",text,width-size(text),""
        }
        function wrapped(text, i, byte, part, count) {
            part=""; count=0
            for (i=1;i<=length(text);i++) {
                byte=substr(text,i,1)
                if (byte !~ /[\200-\277]/) {
                    if (count==width) {line(part); part=""; count=0}
                    count++
                }
                part=part byte
            }
            line(part)
        }
        BEGIN {
            left=ENVIRON["IR_LEFT"]; right=ENVIRON["IR_RIGHT"]
            if (size(left)>width || size(right)>width) {
                if (left!="") wrapped(left)
                if (right!="") wrapped(right)
                exit
            }
            gap=width-size(left)-size(right)
            if (gap<1 && right!="") {
                printf "  │ %s%*s │\n",left,width-size(left),""
                left=""; gap=width-size(right)
            }
            if (gap<0) gap=0
            printf "  │ %s%*s%s │\n",left,gap,"",right
        }
    '
}

panel_begin() {
    printf '\n'
    border '╭' '╮'
    box_row "$1"
    border '├' '┤'
}

panel_end() {
    border '╰' '╯'
}

text_box() {
    panel_begin "$1"
    LC_ALL=C awk -v width="$panel_width" '
        function size(text, copy) {
            copy=text
            gsub(/[\200-\277]/, "", copy)
            return length(copy)
        }
        {
            line=""
            for (i=1;i<=NF;i++) {
                if (line!="" && size(line)+1+size($i)>width) {print line; line=""}
                line=line (line=="" ? "" : " ") $i
            }
            print line
        }
    ' "$2" | while IFS= read -r box_line; do box_row "$box_line"; done
    panel_end
}

title() {
    printf '\n'
    border '╭' '╮'
    printf '%s' "$color"
    box_row "$1"
    printf '%s' "$reset"
    border '╰' '╯'
}

run() {
    printf '\n%s  $' "$muted"
    for argument in "$@"; do
        case "$argument" in
            *[!a-zA-Z0-9_./:=,-]*) printf " '%s'" "$(printf '%s' "$argument" | sed "s/'/'\\\\''/g")" ;;
            *) printf ' %s' "$argument" ;;
        esac
    done
    printf '%s\n' "$reset"
    if "$@"; then
        return 0
    else
        command_status=$?
        printf '%s  ОШИБКА: команда завершилась с кодом %s%s\n' "$red" "$command_status" "$reset" >&2
        return "$command_status"
    fi
}

check_count() {
    case "$1" in
        ''|*[!0-9]*) printf '%s\n' 'Количество документов: целое число, 0 — весь корпус.' >&2; exit 2 ;;
    esac
}

prepare() {
    build_program
    run ./run.sh prepare > build/prepare.log
}

prepare_index() {
    build_program
    if [ ! -f "$index/meta.bin" ]; then
        run ./run.sh restore-index
    fi
}

test_result() {
    test_command=$1
    test_output=$2
    test_details=${3:-summary}
    mkdir -p "$(dirname "$test_output")"
    printf '\n  $ ./build/ir %s\n' "$test_command"
    if [ "$test_details" = full ]; then
        test_state=$(mktemp -d "${TMPDIR:-/tmp}/my-labs-tests.XXXXXX")
        if (
            if ./build/ir "$test_command"; then test_status=0; else test_status=$?; fi
            printf '%s\n' "$test_status" > "$test_state/status"
        ) 2>&1 | tee "$test_output"; then
            test_tee_status=0
        else
            test_tee_status=$?
        fi
        if [ -f "$test_state/status" ]; then
            test_status=$(cat "$test_state/status")
            rm "$test_state/status"
        else
            test_status=1
        fi
        rmdir "$test_state"
        if [ "$test_tee_status" -ne 0 ]; then return "$test_tee_status"; fi
    elif ./build/ir "$test_command" > "$test_output" 2>&1; then
        test_status=0
    else
        test_status=$?
    fi
    if [ "$test_status" -ne 0 ]; then
        if [ "$test_details" != full ]; then cat "$test_output" >&2; fi
        printf '\nПроверки завершились с ошибкой: %s\n' "$test_status" >&2
        return "$test_status"
    fi
    if [ "$test_details" != full ]; then
        test_summary=$(awk '/Итого:|failures[)]/ {summary=$0} END {print summary}' "$test_output")
        if [ -z "$test_summary" ]; then
            cat "$test_output"
        else
            printf '  Тесты: %s\n' "$test_summary"
        fi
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
    case "$number_value" in
        *[!0-9]*) ;;
        *) number_value=$(printf '%s\n' "$number_value" | awk '{s=$0; result=""; while(length(s)>3){result=" " substr(s,length(s)-2) result; s=substr(s,1,length(s)-3)} print s result}') ;;
    esac
    box_row "$3" "$number_value${4:-}"
}

build_program() {
    mkdir -p build
    printf '\n%s  $ make -j4%s\n' "$muted" "$reset"
    if make -j4 > build/build.log 2>&1; then
        printf '%s  Сборка готова%s\n' "$green" "$reset"
    else
        cat build/build.log
        printf '%s  ОШИБКА СБОРКИ%s\n' "$red" "$reset" >&2
        return 1
    fi
}

capture() {
    capture_file=$1
    shift
    printf '\n%s  $' "$muted"
    for argument in "$@"; do printf ' %s' "$argument"; done
    printf ' > %s 2>&1%s\n' "$capture_file" "$reset"
    printf '  Выполняется…\n'
    if "$@" > "$capture_file" 2>&1; then
        return 0
    else
        capture_status=$?
        printf '%s  ОШИБКА: код %s%s\n' "$red" "$capture_status" "$reset" >&2
        cat "$capture_file"
        return "$capture_status"
    fi
}

console_graph() {
    graph_columns=$((panel_width + 6))
    IR_REFRESH=$refresh ./sh/graph.sh "$1" "$2" "$graph_columns" "${IR_GRAPH_MODE:-image}"
}

code_owner() {
    code_source=$1
    code_function=$2
    printf '\n  Исходник: %s · %s\n' "$1" "$2"
}

flow_begin() {
    printf '\n  %s\n' "$1"
    flow_first=yes
    flow_source=$code_source
    flow_function=$code_function
}

flow_step() {
    if [ "$flow_first" = no ]; then printf '    ↓\n'; fi
    flow_first=no
    printf '  %s\n' "$1"
    if [ "$2" != "$flow_source" ]; then
        printf '    %s · %s\n' "$2" "$3"
    elif [ "$3" != "$flow_function" ]; then
        printf '    %s\n' "$3"
    fi
    flow_source=$2
    flow_function=$3
}
