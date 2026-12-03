#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
make -j4
make build/extract_text
./lab02_crawler/start_mongodb.sh
work=$(mktemp -d /tmp/mai-plan.XXXXXX)
trap 'rm -rf "$work"' EXIT
pass() { printf '\n[OK] %s\n' "$1"; }
fail() { printf '\n[FAIL] %s\n' "$1" >&2; exit 1; }
printf 'Hello, WORLD! СОЮЗ-2 3.14\n' | ./build/ir tokenize > "$work/tokens"
printf 'hello\nworld\nсоюз-2\n3.14\n' > "$work/expected"
cmp "$work/tokens" "$work/expected"; pass 'ЛР3: токены — точное сравнение CLI'
printf 'ракеты\nPARTICLES\n' | ./build/ir stem > "$work/stem"
printf 'ракет\nparticl\n' > "$work/expected"
cmp "$work/stem" "$work/expected"; pass 'ЛР4: основы — точное сравнение CLI'
./build/ir test-corpus
./build/ir test-tokenizer; ./build/ir test-stemmer

printf 'matrices\nnuclei\nindices\nspectra\ndata\naxes\n' | ./build/ir lemma > "$work/lemma"
printf 'matrix\nnucleus\nindex\nspectrum\ndatum\naxes\n' > "$work/expected_lemma"
cmp "$work/lemma" "$work/expected_lemma"
sed 's/^nuclei nucleus$/nuclei nucleon/' lab04_stemmer/lemma_exceptions.txt > "$work/lemma_dictionary.txt"
printf 'nuclei\n' | IR_LEMMA_DICTIONARY="$work/lemma_dictionary.txt" ./build/ir lemma > "$work/changed_lemma"
printf 'nucleon\n' > "$work/expected_changed"
cmp "$work/changed_lemma" "$work/expected_changed"
if printf 'nuclei\n' | IR_LEMMA_DICTIONARY="$work/missing_dictionary.txt" ./build/ir lemma; then
 fail 'Отсутствующий словарь лемм принят'
else
 test "$?" -eq 2
fi
pass 'ЛР4: WordNet из файла, неоднозначность, замена словаря и ошибка чтения'

./build/ir test-zipf; pass 'ЛР5: частоты, рост таблицы, сортировка и параметры закона Ципфа'
./build/ir test-crawler; pass 'ЛР2: MongoDB, HTTP200/304/изменение, сохранение gzip и SHA256'
printf 'Dark matter particles\n' | gzip > "$work/a.gz"
printf 'Dark quark\n' | gzip > "$work/b.gz"
printf 'Higgs boson\n' | gzip > "$work/c.gz"
printf 'id\tpath\turl\ttitle\tjournal\n0\t%s/a.gz\thttps://example.org/a\tA\tJournal A\n1\t%s/b.gz\thttps://example.org/b\tB\tJournal B\n2\t%s/c.gz\thttps://example.org/c\tC\tJournal B\n' "$work" "$work" "$work" > "$work/docs.tsv"
./build/ir prepare "$work/docs.tsv" "$work/prepared.tsv"
cmp "$work/docs.tsv" "$work/prepared.tsv"; pass 'ЛР1: каталог, последовательные ID и существующие файлы'
sed 's|/a.gz|/missing.gz|' "$work/docs.tsv" > "$work/bad.tsv"
if ./build/ir prepare "$work/bad.tsv" "$work/rejected.tsv"; then fail 'пропущен отсутствующий файл'; fi
pass 'ЛР1: отсутствующий файл отклонён'
printf 'file\tsource_bytes\twords\na.gz\t100\t99\nb.gz\t70\t99\nc.gz\t70\t99\n' > "$work/sources.tsv"
./build/ir corpus-stats "$work/sources.tsv" "$work" "$work/corpus.json"
grep -q '"documents":3' "$work/corpus.json"
grep -q '"words":7' "$work/corpus.json"
grep -q '"source_manifest_words":297' "$work/corpus.json"; pass 'ЛР1: статистика трёх документов через CLI'
printf '<article><body><p>Dark <italic>matter</italic>.</p><ref-list>Excluded reference</ref-list></body></article>' > "$work/article.xml"
./build/extract_text "$work/article.xml" "$work/article.txt"
grep -q 'Dark matter' "$work/article.txt"
if grep -q 'Excluded' "$work/article.txt"; then fail 'Ссылки попали в текст'; fi
printf '<article><title>Missing body</title></article>' > "$work/no_body.xml"
if ./build/extract_text "$work/no_body.xml" "$work/rejected.txt"; then fail 'XML без body принят'; fi
pdftotext -layout lab01_corpus/data/raw_samples/1000.pdf "$work/pdf.txt"
test -s "$work/pdf.txt"; pass 'ЛР1: XML body без ссылок, отклонение XML без body и текст PDF'
./build/ir zipf "$work/docs.tsv" "$work/zipf.json" "$work/zipf.svg"
grep -q '"total_tokens":7' "$work/zipf.json"
grep -q '<svg' "$work/zipf.svg"; pass 'ЛР5: 7 токенов, частоты и SVG'
for mode in raw stem lemma; do
 ./build/ir build "$work/docs.tsv" "$work/index_$mode" "$mode" 2
 printf 'DARK\n' | ./build/ir search "$work/index_$mode" --json --order id > "$work/dark_search"
 ./build/ir postings "$work/index_$mode" DARK > "$work/dark_postings"
 grep -q '"ids":\[0,1\]' "$work/dark_search"
 grep -q 'Документов с термом: 2' "$work/dark_postings"
 grep -q '^  0: ' "$work/dark_postings"
 grep -q '^  1: ' "$work/dark_postings"
 if ./build/ir postings "$work/index_$mode" 'dark matter' > "$work/absent_postings" 2>&1; then
  fail 'два токена приняты как один'
 else
  test "$?" -eq 2
 fi
 ./build/ir postings "$work/index_$mode" missing > "$work/missing_postings"
 grep -q 'Документов с термом: 0' "$work/missing_postings"
 printf 'dark matter\ndark || higgs\ndark !quark\n  (dark || higgs)   !quark\n' | ./build/ir search "$work/index_$mode" --json > "$work/answers"
 grep -q '"ids":\[0\]' "$work/answers"
 grep -q '"ids":\[0,1,2\]' "$work/answers"
 grep -q '"ids":\[0,2\]' "$work/answers"
 if printf '(dark\n' | ./build/ir search "$work/index_$mode" --json; then fail 'синтаксическая ошибка принята'; fi
 pass "ЛР7/8: индекс $mode, маленькие блоки, И/ИЛИ/НЕ/скобки и ошибка запроса"
done
if printf 'dark\n' | IR_LEMMA_DICTIONARY="$work/lemma_dictionary.txt" ./build/ir search "$work/index_lemma" --json; then
 fail 'Индекс принят после изменения словаря лемм'
else
 test "$?" -eq 2
fi
pass 'ЛР7: изменённый словарь требует перестроения индекса'
./build/ir test-search; pass 'ЛР8: булев поиск, HTTP, JSON и цитаты'
./build/ir selftest; pass 'Полный встроенный набор'
printf '\nTEST PLAN PASSED\n'
