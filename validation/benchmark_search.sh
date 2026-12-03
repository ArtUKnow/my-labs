#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
make -j4
work=${IR_WORK_DIR:-../my_labs_materials/work}
checks=${IR_CHECKS_DIR:-../my_labs_materials/checks}
mkdir -p "$work" "$checks"
queries=$work/benchmark_queries.txt
: > "$queries"
for repeat in $(seq 1 8); do
 printf '%s\n' 'dark matter' '(neutrino || quark) mass' 'higgs !boson' '((dark || black) (matter || hole)) || (neutrino !electron)' '(the || a || and) !(particle || field)' >> "$queries"
done
./build/ir search lab01_corpus/data/native_index --json --limit 0 < "$queries" > "$checks/search_benchmark_current.jsonl"
