#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
if lsof -nP -iTCP:27017 -sTCP:LISTEN >/dev/null 2>&1; then
    exit 0
fi
if ! command -v mongod >/dev/null 2>&1; then
    printf '%s\n' 'MongoDB не установлена. macOS: brew install mongodb/brew/mongodb-community' >&2
    exit 1
fi
mkdir -p lab02_crawler/data/mongodb
nohup mongod --dbpath lab02_crawler/data/mongodb --bind_ip 127.0.0.1 --port 27017 \
    --wiredTigerCacheSizeGB 0.25 --logpath "$PWD/lab02_crawler/data/mongodb/server.log" > lab02_crawler/data/mongodb/start.log 2>&1 &
for attempt in $(seq 1 100); do
    if lsof -nP -iTCP:27017 -sTCP:LISTEN >/dev/null 2>&1; then exit 0; fi
    sleep 0.1
done
cat lab02_crawler/data/mongodb/start.log >&2
exit 1
