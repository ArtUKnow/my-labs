#!/bin/sh
set -eu
cd "$(dirname "$0")"

prepare_program() {
    if [ ! -x build/ir ]; then
        make -j4
    fi
}

prepare_paths() {
    prepare_program
    if [ ! -f lab01_corpus/data/native_documents.tsv ]; then
        ./build/ir prepare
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
    ./build/ir mongo-import lab01_corpus/data/native_documents.tsv "mongodb://127.0.0.1:27017/?serverSelectionTimeoutMS=5000" mai_labs
    ;;
  web)
    ./lab02_crawler/start_mongodb.sh
    prepare_paths
    prepare_index
    ./build/ir serve --index-dir lab01_corpus/data/native_index --port 8000
    ;;
  prepare)
    prepare_program
    ./build/ir prepare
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
    ./build/ir mongo-import lab01_corpus/data/native_documents.tsv 'mongodb://127.0.0.1:27017/?serverSelectionTimeoutMS=5000' mai_labs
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
