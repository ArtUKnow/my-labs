#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
if [ -n "${MAI_PDFLATEX:-}" ]; then
    compiler=$MAI_PDFLATEX
elif command -v pdflatex >/dev/null 2>&1; then
    compiler=$(command -v pdflatex)
elif [ -x "$HOME/Library/TinyTeX/bin/universal-darwin/pdflatex" ]; then
    compiler="$HOME/Library/TinyTeX/bin/universal-darwin/pdflatex"
else
    printf '%s\n' 'Нужен pdfLaTeX: TeX Live с пакетами cyrillic, lh, cm-super, babel-russian, babel-english, csquotes, listings, colortbl.' >&2
    exit 1
fi
PATH="$(dirname "$compiler"):$PATH"
export PATH
reports=${IR_REPORTS_DIR:-../my_labs_materials/reports}
for number in 01 02 03 04 05 07 08; do
    (cd "$reports/latex/lab$number" && "$compiler" -interaction=nonstopmode -halt-on-error report.tex && "$compiler" -interaction=nonstopmode -halt-on-error report.tex)
    cp "$reports/latex/lab$number/report.pdf" "$reports/lab$number.pdf"
done
