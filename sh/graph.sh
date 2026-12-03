#!/bin/sh
set -eu
project=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
cd "$project"
kind=${1:-}
input=${2:-}
columns=${3:-74}
display=${4:-image}
case "$display" in
    image|--text|--no-open) ;;
    *) printf '%s\n' 'Режим графика: image, --text или --no-open.' >&2; exit 2 ;;
esac
case "$columns" in
    ''|*[!0-9]*) printf '%s\n' 'Нужна целая ширина графика.' >&2; exit 2 ;;
esac
if [ "$columns" -lt 40 ]; then columns=40; fi
if [ "$columns" -gt 120 ]; then columns=120; fi
for program in gnuplot jq; do
    if ! command -v "$program" >/dev/null 2>&1; then
        printf 'Для графиков нужен %s. Установка: brew install gnuplot jq\n' "$program" >&2
        exit 1
    fi
done
case "$kind" in
    zipf|time) ;;
    *) printf '%s\n' 'Запуск: sh/graph.sh zipf|time ИЗМЕРЕНИЯ.json [ШИРИНА]' >&2; exit 2 ;;
esac
work=$(mktemp -d /tmp/mai-plot.XXXXXX)
trap 'rm -rf "$work"' EXIT HUP INT TERM
if [ "$kind" = zipf ]; then
    jq -er '
        .points |
        if type != "array" or length == 0 then error("Нет точек распределения") else . end |
        .[] |
        if ([.rank, .freq, .zipf] | all(type == "number" and . > 0))
        then [.rank, .freq, .zipf] | @tsv
        else error("Некорректная точка распределения") end
    ' "$input" > "$work/points.tsv"
else
    jq -er '
        .timing_points |
        if type != "array" or length == 0 then error("Нет измерений времени") else . end |
        .[] |
        if ([.bytes, .ms] | all(type == "number" and . >= 0))
        then [.bytes / 1024, .ms] | @tsv
        else error("Некорректное измерение времени") end
    ' "$input" > "$work/points.tsv"
fi
mode=mono
if [ -t 1 ] && [ "${TERM:-dumb}" != dumb ] && [ "${NO_COLOR+x}" != x ]; then mode=ansi; fi
plot_locale=$(locale -a | awk 'tolower($0) ~ /^(c|en_us)[.]utf-?8$/ {print; exit}')
plot_locale=${plot_locale:-C}
if [ "$display" = --text ]; then
    LC_ALL="$plot_locale" gnuplot -c sh/graph.gnuplot "$kind" "$work/points.tsv" "$columns" "$mode" '' > "$work/plot.txt"
    tr -d '\014' < "$work/plot.txt"
else
    image_key=$({ LC_ALL=C shasum -a 256 "$input" sh/graph.gnuplot; gnuplot --version; printf '%s' "$kind"; } | LC_ALL=C shasum -a 256 | awk '{print $1}')
    mkdir -p build/plots
    image="build/plots/$image_key.png"
    if [ ! -s "$image" ] || [ "${IR_REFRESH:-no}" = yes ]; then
        LC_ALL="$plot_locale" gnuplot -c sh/graph.gnuplot "$kind" "$work/points.tsv" "$columns" "$mode" "$work/plot.png"
        mv "$work/plot.png" "$image"
    fi
    printf '\n  График: %s/%s\n' "$project" "$image"
    if [ "$display" != --no-open ] && [ -t 1 ]; then
        if [ "${TERM_PROGRAM:-}" = iTerm.app ] || [ "${TERM_PROGRAM:-}" = WezTerm ]; then
            printf '\033]1337;File=inline=1;width=auto;height=auto;preserveAspectRatio=1:'
            base64 < "$image" | tr -d '\n'
            printf '\a\n'
        elif [ -n "${KITTY_WINDOW_ID:-}" ] && command -v kitten >/dev/null 2>&1; then
            kitten icat "$image"
        else
            printf '  Открываю настоящий график в Просмотре.\n'
            open -a Preview "$image"
        fi
    fi
fi
printf '  Точек измерения: %s\n' "$(wc -l < "$work/points.tsv" | tr -d ' ')"
