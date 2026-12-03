#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
mode=${1:-results}
case "$mode" in
    results) ;;
    crawl) count=${2:-3}; check_count "$count" ;;
    *) printf '%s\n' 'Запуск: sh/lab02.sh [results | crawl КОЛИЧЕСТВО]' >&2; exit 2 ;;
esac
title '2. Поисковый робот'
prepare
mkdir -p build/lab02
title 'Проверка загрузки и обновления одной страницы'
printf '%s\n' 'Локальный HTTP-сервер воспроизводит ответы 200, 304 и изменение содержимого.'
run ./build/ir test-crawler
if [ "$mode" = crawl ]; then
    cat > build/lab02/crawler.yaml <<EOF
db:
  uri: mongodb://127.0.0.1:27017/?serverSelectionTimeoutMS=5000
  name: mai_labs_practice
logic:
  workers: 4
  delay: 0.05
  timeout: 30
  max_pages: 0
  recrawl_after: 0
  retry_delay: 60
corpus:
  mongodb: $corpus
  documents: $count
  include_landing: true
EOF
    title 'Загрузка оригиналов выбранных статей в mai_labs_practice'
    run ./build/ir crawl build/lab02/crawler.yaml
else
    printf '\nЗагрузить оригиналы трёх статей: ./sh/lab02.sh crawl 3\n'
fi
