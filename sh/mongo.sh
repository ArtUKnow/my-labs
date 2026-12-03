#!/bin/sh
set -eu
project=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
cd "$project"
./lab02_crawler/start_mongodb.sh
printf '\nMongoDB: mai_labs\n\n'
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
exec mongosh 'mongodb://127.0.0.1:27017/mai_labs'
