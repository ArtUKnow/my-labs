#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
make -j4
./run.sh prepare >/dev/null
mkdir -p build/audit
./build/ir build mongodb://127.0.0.1:27017/mai_labs build/audit/index_from_mongo stem 5000000
for file in dictionary.bin postings.bin documents.bin meta.bin; do
    cmp "lab01_corpus/data/native_index/$file" "build/audit/index_from_mongo/$file"
    printf '[OK] MongoDB corpus: identical %s\n' "$file"
done
