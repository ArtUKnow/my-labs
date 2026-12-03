#!/bin/sh
set -eu
cd "$(dirname "$0")"

prepare_program() {
    if [ ! -x build/ir ]; then
        make -j4
    fi
}

restore_corpus() {
    ./lab02_crawler/start_mongodb.sh
    expected=$(sed -n 's/.*"documents": \([0-9]*\).*/\1/p' lab02_crawler/data/articles.snapshot.json)
    actual=$(mongosh --quiet 'mongodb://127.0.0.1:27017/mai_labs' --eval 'db.articles.countDocuments()')
    if [ "$actual" = "$expected" ]; then return 0; fi
    if [ "$actual" != 0 ]; then
        printf '%s\n' 'Коллекция articles заполнена частично. Автоматическое восстановление остановлено, существующие записи сохранены.' >&2
        return 1
    fi
    mkdir -p lab02_crawler/data
    if [ ! -f lab02_crawler/data/articles.archive.gz ] || [ ! -f lab02_crawler/data/articles.archive.gz.sha256 ]; then
        gh release download cpp-labs-v1 --repo ArtUKnow/my-labs --pattern articles.archive.gz --pattern articles.archive.gz.sha256 --dir lab02_crawler/data --skip-existing
    fi
    (cd lab02_crawler/data && LC_ALL=C shasum -a 256 -c articles.archive.gz.sha256)
    mongorestore --uri 'mongodb://127.0.0.1:27017' --archive=lab02_crawler/data/articles.archive.gz --gzip --nsInclude='mai_labs.articles'
}
prepare_paths() {
    ./lab02_crawler/start_mongodb.sh
    if ! ./build/ir catalog mongodb://127.0.0.1:27017/mai_labs 1 >/dev/null; then
        restore_corpus
    fi
}

prepare_index() {
    prepare_program
    if [ ! -f lab01_corpus/data/native_index/meta.bin ]; then
        mkdir -p lab01_corpus/data/native_index
        (cd lab07_index/results && LC_ALL=C shasum -a 256 -c native_index.tar.gz.sha256)
        tar -xzf lab07_index/results/native_index.tar.gz -C lab01_corpus/data/native_index
    fi
}

case "${1:-help}" in
  6)
    printf '%s\n' 'Лабораторная 6 удалена.' >&2
    exit 2
    ;;
  1|2|3|4|5|7|8)
    prepare_paths
    if [ "$1" = 2 ]; then ./lab02_crawler/start_mongodb.sh; fi
    if [ "$1" = 8 ]; then prepare_index; fi
    ./build/ir demo "$1"
    ;;
  build)
    make -j4
    ;;
  test3)
    make -j4
    ./build/ir test-tokenizer
    ;;
  test4)
    make -j4
    ./build/ir test-stemmer
    ;;
  test)
    ./lab02_crawler/start_mongodb.sh
    make -j4
    ./build/ir selftest
    ;;
  search)
    prepare_index
    shift
    if [ "$#" -gt 0 ]; then
      printf '%s\n' "$*" | ./build/ir search lab01_corpus/data/native_index --json --limit 50
    else
      ./build/ir search lab01_corpus/data/native_index --json --limit 50
    fi
    ;;
  mongo)
    ./lab02_crawler/start_mongodb.sh
    ;;
  mongo-import)
    prepare_program
    prepare_paths
    ./lab02_crawler/start_mongodb.sh
    restore_corpus
    ;;
  web)
    ./lab02_crawler/start_mongodb.sh
    prepare_paths
    prepare_index
    ./build/ir serve --index-dir lab01_corpus/data/native_index --port 8000
    ;;
  prepare)
    prepare_program
    prepare_paths
    ./build/ir catalog mongodb://127.0.0.1:27017/mai_labs
    ;;
  restore-index)
    mkdir -p lab01_corpus/data/native_index
    (cd lab07_index/results && LC_ALL=C shasum -a 256 -c native_index.tar.gz.sha256)
    tar -xzf lab07_index/results/native_index.tar.gz -C lab01_corpus/data/native_index
    ;;
  restore-mongo)
    prepare_program
    prepare_paths
    ./lab02_crawler/start_mongodb.sh
    make build/import_raw
    mkdir -p lab02_crawler/data
    if [ ! -f lab02_crawler/data/html_for_mongo.sqlite ] || [ ! -f lab02_crawler/data/html_for_mongo.sqlite.sha256 ]; then
    gh release download cpp-labs-v1 --repo ArtUKnow/my-labs --pattern html_for_mongo.sqlite --pattern html_for_mongo.sqlite.sha256 --dir lab02_crawler/data --skip-existing
    fi
    (cd lab02_crawler/data && LC_ALL=C shasum -a 256 -c html_for_mongo.sqlite.sha256)
    restore_corpus
    ./build/import_raw lab02_crawler/data/html_for_mongo.sqlite 'mongodb://127.0.0.1:27017/?serverSelectionTimeoutMS=5000' mai_labs
    ;;
  download-raw)
    if [ -e lab02_crawler/data/scoap3_raw.sqlite ]; then
      printf '%s\n' 'Raw database already exists.' >&2
      exit 1
    fi
    mkdir -p lab02_crawler/data/raw_parts
    gh release download cpp-labs-v1 --repo ArtUKnow/my-labs --pattern 'scoap3_raw.sqlite.part*' --pattern SHA256SUMS --dir lab02_crawler/data/raw_parts --skip-existing
    (cd lab02_crawler/data/raw_parts && LC_ALL=C shasum -a 256 -c SHA256SUMS)
    cat lab02_crawler/data/raw_parts/scoap3_raw.sqlite.part* > lab02_crawler/data/scoap3_raw.sqlite.tmp
    mv lab02_crawler/data/scoap3_raw.sqlite.tmp lab02_crawler/data/scoap3_raw.sqlite
    ;;
  *)
    printf '%s\n' './run.sh build' './run.sh test' './run.sh test3' './run.sh test4' './run.sh search dark matter' './run.sh web' './run.sh prepare' './run.sh restore-index' './run.sh download-raw'
    ;;
esac
