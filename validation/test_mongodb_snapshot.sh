#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
restore_database=mai_restore_test_$$
trap 'mongosh --quiet "mongodb://127.0.0.1:27017/$restore_database" --eval "db.dropDatabase()" >/dev/null' EXIT
(cd lab02_crawler/data && LC_ALL=C shasum -a 256 -c articles.archive.gz.sha256)
mongorestore --uri mongodb://127.0.0.1:27017 --gzip --archive=lab02_crawler/data/articles.archive.gz \
    --nsFrom='mai_labs.articles' --nsTo="$restore_database.articles"
expected=$(sed -n 's/.*"documents": \([0-9]*\).*/\1/p' lab02_crawler/data/articles.snapshot.json)
actual=$(mongosh --quiet "mongodb://127.0.0.1:27017/$restore_database" --eval 'db.articles.countDocuments()')
test "$actual" = "$expected"
./build/ir catalog "mongodb://127.0.0.1:27017/$restore_database" 7
work=${IR_WORK_DIR:-../my_labs_materials/work}
mkdir -p "$work"
./build/ir build "mongodb://127.0.0.1:27017/$restore_database" "$work/restored_seven" stem 10000 7
printf '[OK] BSON snapshot restored into empty database; %s articles; typed catalog and indexing work without TSV\n' "$actual"
