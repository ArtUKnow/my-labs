#!/bin/sh
set -eu
. "$(dirname "$0")/functions.sh"
./lab02_crawler/start_mongodb.sh
mongo_query() {
    IR_MONGO_ACTION=$1 IR_MONGO_VALUE=${2:-} IR_MONGO_LIMIT=${3:-3} \
        mongosh "$corpus" --quiet --file sh/mongo_queries.js
}

menu_query() {
    clear_console
    if mongo_query "$@"; then
        printf '\n  Запрос выполнен. Можно выбрать следующий.\n'
    else
        printf '\n  Запрос не выполнен. Проверьте параметры и повторите.\n' >&2
    fi
}

mongo_menu() {
    while :; do
        title 'MongoDB: просмотр данных'
        panel_begin 'Готовые запросы'
        box_row '1. Default' 'Коллекции, счётчики, примеры статей'
        box_row '2. Состав базы' 'Коллекции и количество записей'
        box_row '3. Статья по ID' 'Указать номер'
        box_row '4. Найти dark matter' 'Типовой поиск по названию'
        box_row '5. Скачанные оригиналы' 'Документы raw_documents'
        box_row '6. Незавершённая загрузка' 'Очередь raw_queue'
        box_row '7. Custom' 'Коллекция, поле, значение, лимит'
        box_row '8. Обычная консоль mongosh' 'Ввод любых команд вручную'
        box_row '0. Назад'
        panel_end
        ask 'Запрос' 1
        case "$answer" in
            0) return 0 ;;
            1|default) menu_query default ;;
            2) menu_query summary ;;
            3)
                ask 'ID статьи' 0
                menu_query article "$answer"
                ;;
            4) menu_query search 'dark matter' 3 ;;
            5) menu_query raw ;;
            6) menu_query queue ;;
            7|custom)
                panel_begin 'Коллекция'
                box_row '1. articles' 'Подготовленные статьи'
                box_row '2. raw_documents' 'Скачанные оригиналы'
                box_row '3. raw_queue' 'Задания робота'
                panel_end
                ask 'Коллекция' 1
                case "$answer" in
                    1|articles) collection=articles; fields='_id, title, journal, record_id, url'; default_field=title; default_value='dark matter' ;;
                    2|raw_documents) collection=raw_documents; fields='url, source, record_id'; default_field=source; default_value='Physics Letters B' ;;
                    3|raw_queue) collection=raw_queue; fields='url, state'; default_field=state; default_value=pending ;;
                    *) printf '  Такой коллекции нет в меню.\n'; continue ;;
                esac
                printf '\n  Поля: %s\n' "$fields"
                ask 'Поле' "$default_field"; field=$answer
                case "$field" in
                    _id) default_value=0 ;;
                    record_id) default_value=633 ;;
                    journal|source) default_value='Physics Letters B' ;;
                    url) default_value='repo.scoap3.org' ;;
                esac
                ask 'Значение' "$default_value"; value=$answer
                ask 'Сколько записей (1–50)' 3; limit=$answer
                IR_MONGO_COLLECTION=$collection IR_MONGO_FIELD=$field menu_query custom "$value" "$limit"
                ;;
            8) clear_console; mongosh "$corpus" ;;
            *) printf '  Выберите запрос из меню.\n'; continue ;;
        esac
    done
}

case "${1:-}" in
    --menu) mongo_menu; exit 0 ;;
    default|summary|raw|queue) mongo_query "$1"; exit 0 ;;
    article|search) mongo_query "$1" "${2:-}" "${3:-3}"; exit 0 ;;
    --shell) ;;
    '') if [ -t 0 ]; then mongo_menu; exit 0; fi ;;
    *) printf '%s\n' 'Запуск: sh/mongo.sh --menu | --shell | default | summary | article ID | search ТЕКСТ [ЛИМИТ]' >&2; exit 2 ;;
esac

printf '\nMongoDB\n\n'
printf '%s\n' \
    'show dbs                         — базы данных' \
    'use mai_labs                     — выбрать нашу базу' \
    'show collections                 — коллекции' \
    'db.articles.countDocuments()     — количество статей' \
    'db.articles.find({}, {text_gzip:0}).limit(3) — первые статьи' \
    'db.articles.findOne({_id:0}, {text_gzip:0})  — статья по ID' \
    'db.raw_documents.find({}, {raw_gzip:0}).limit(3) — исходные документы' \
    'exit                             — выйти' \
    ''
exec mongosh "$corpus"
