#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
command -v tectonic >/dev/null 2>&1 || { printf '%s\n' 'Нужен Tectonic (XeLaTeX), установленный Times New Roman.' >&2; exit 1; }
for number in 01 02 03 04 05 07 08; do
    tectonic "reports/sources/lab$number.tex"
    cp "reports/sources/lab$number.pdf" "reports/lab$number.pdf"
done
