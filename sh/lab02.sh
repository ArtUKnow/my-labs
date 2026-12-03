#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
if [ "${1:-}" = --menu ] || { [ "$#" -eq 0 ] && [ -t 0 ]; }; then
    choose_preset 2
    set -- "$preset_mode" "$preset_count"
fi
mode=${1:-results}
case "$mode" in
    results) ;;
    crawl) count=${2:-3}; check_count "$count" ;;
    *) printf '%s\n' 'Запуск: sh/lab02.sh [results | crawl КОЛИЧЕСТВО]' >&2; exit 2 ;;
esac
title '2. Поисковый робот'
code_owner 'lab02_crawler/crawler.cpp' 'ir_crawler_main'
flow_begin 'Путь данных: проверка робота'
flow_step 'Локальный HTTP-сервер' 'lab02_crawler/crawler_tests.cpp' 'serve'
flow_step 'Параллельная загрузка' 'lab02_crawler/crawler_workers.h' 'download_worker'
flow_step 'Проверка содержимого и продолжения очереди' 'lab02_crawler/crawler_parallel_tests.cpp' 'ir_crawler_parallel_tests'
prepare
mkdir -p build/lab02
panel_begin 'Что проверяем'
box_row 'Первый запрос' 'HTTP 200: сохранить страницу'
box_row 'Страница та же' 'HTTP 304: оставить прежний текст'
box_row 'Страница изменилась' 'HTTP 200: обновить текст'
panel_end
capture build/lab02/tests.txt ./build/ir test-crawler
sed -n '/^\[OK\]/p' build/lab02/tests.txt > build/lab02/steps.txt
text_box 'Результат: загрузка и обновление' build/lab02/steps.txt
panel_begin 'Параллельность и продолжение загрузки'
box_row 'Проверка четырёх одновременных запросов' 'ПРОЙДЕНО'
box_row 'Возобновление и восемь разных документов' 'ПРОЙДЕНО'
box_row 'Подробный журнал' 'build/lab02/tests.txt'
panel_end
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
