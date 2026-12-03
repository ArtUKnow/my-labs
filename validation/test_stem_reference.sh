#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
make -j4
reference=build/stem_reference
mkdir -p "$reference"
source=https://raw.githubusercontent.com/snowballstem/snowball-data/019921c3a41c2b70063ee3feb215a00c8e594597
if [ ! -f "$reference/porter_voc.txt" ]; then
    curl --fail --location --retry 2 --output "$reference/porter_voc.txt.tmp" "$source/porter/voc.txt"
    mv "$reference/porter_voc.txt.tmp" "$reference/porter_voc.txt"
fi
printf '%s\n' 'fe09ef577f1c8e4872b79a4f6995e62d782bbdbcda03f65a5ddd3e07b8b0044f  porter_voc.txt' > "$reference/check.sha256"
(cd "$reference" && LC_ALL=C shasum -a 256 -c check.sha256)
if [ ! -f "$reference/porter_output.txt" ]; then
    curl --fail --location --retry 2 --output "$reference/porter_output.txt.tmp" "$source/porter/output.txt"
    mv "$reference/porter_output.txt.tmp" "$reference/porter_output.txt"
fi
printf '%s\n' '6b91a82e05fb70a829af2fcc757599d2db3eccf9f3255343199817efbb4618a1  porter_output.txt' > "$reference/check.sha256"
(cd "$reference" && LC_ALL=C shasum -a 256 -c check.sha256)
if [ ! -f "$reference/russian_voc.txt" ]; then
    curl --fail --location --retry 2 --output "$reference/russian_voc.txt.tmp" "$source/russian/voc.txt"
    mv "$reference/russian_voc.txt.tmp" "$reference/russian_voc.txt"
fi
printf '%s\n' '6e4cd2ed5c908fe3d4cabaa74a088d9043cb626417c1eadc2c157cafbf9772a0  russian_voc.txt' > "$reference/check.sha256"
(cd "$reference" && LC_ALL=C shasum -a 256 -c check.sha256)
if [ ! -f "$reference/russian_output.txt" ]; then
    curl --fail --location --retry 2 --output "$reference/russian_output.txt.tmp" "$source/russian/output.txt"
    mv "$reference/russian_output.txt.tmp" "$reference/russian_output.txt"
fi
printf '%s\n' 'c6265f9071e41b24590d567ea69181f5781790930907c77b28044f1d71b1bab3  russian_output.txt' > "$reference/check.sha256"
(cd "$reference" && LC_ALL=C shasum -a 256 -c check.sha256)
for language in porter russian; do
    ./build/ir stem < "$reference/${language}_voc.txt" > "$reference/${language}_actual.txt"
    cmp "$reference/${language}_output.txt" "$reference/${language}_actual.txt"
    cases=$(wc -l < "$reference/${language}_voc.txt" | tr -d " ")
    printf '%s: %s слов, расхождений нет\n' "$language" "$cases"
done
