#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
make -j4
./run.sh prepare
work=${IR_WORK_DIR:-../my_labs_materials/work}
mkdir -p "$work"
for mode in raw stem lemma; do
    ./build/ir build mongodb://127.0.0.1:27017/mai_labs "$work/index_$mode" "$mode" 5000000
    ./build/ir evaluate "$work/index_$mode" lab04_stemmer/results/queries.tsv \
        lab04_stemmer/results/qrels.tsv "lab04_stemmer/results/evaluation_$mode.json"
    ./build/ir evaluate "$work/index_$mode" lab04_stemmer/results/queries.tsv \
        lab04_stemmer/results/qrels.tsv "lab04_stemmer/results/evaluation_${mode}_id.json" --order id
done
