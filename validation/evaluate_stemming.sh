#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
make -j4
./run.sh prepare
mkdir -p build/audit
for mode in raw stem lemma; do
    ./build/ir build lab01_corpus/data/native_documents.tsv "build/audit/index_$mode" "$mode" 5000000
    ./build/ir evaluate "build/audit/index_$mode" lab04_stemmer/results/queries.tsv \
        lab04_stemmer/results/qrels.tsv "lab04_stemmer/results/evaluation_$mode.json"
done
