#!/bin/sh
set -eu
project=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
cd "$project"
label='ru.mai.ir.search'
domain="gui/$(id -u)"
agent="$HOME/Library/LaunchAgents/$label.plist"
service="$HOME/Library/Application Support/MAILabs"

case "${1:-start}" in
    run)
        exec ./build/ir serve --index-dir lab01_corpus/data/native_index --port 8000
        ;;
    start)
        if launchctl print "$domain/$label" >/dev/null 2>&1; then
            printf 'Сервис поиска уже запущен независимо от Codex.\n'
        else
            if [ ! -x build/ir ] || [ ! -f lab01_corpus/data/native_index/meta.bin ]; then
                printf '%s\n' 'Сначала выполните make и ./run.sh restore-index.' >&2
                exit 1
            fi
            if lsof -nP -iTCP:8000 -sTCP:LISTEN >/dev/null 2>&1; then
                printf '%s\n' 'Порт 8000 занят другим процессом. Остановите его перед запуском сервиса.' >&2
                exit 1
            fi
            ./lab02_crawler/start_mongodb.sh
            mkdir -p "$HOME/Library/LaunchAgents" build
            mkdir -p "$service/lab01_corpus/data/native_index" "$service/lab08_search" "$service/lab04_stemmer"
            cp build/ir "$service/ir"
            cp lab08_search/index.html "$service/lab08_search/index.html"
            cp lab04_stemmer/lemma_exceptions.txt "$service/lab04_stemmer/lemma_exceptions.txt"
            for file in dictionary.bin postings.bin documents.bin meta.bin; do
                cp "lab01_corpus/data/native_index/$file" "$service/lab01_corpus/data/native_index/$file"
            done
            escaped_service=$(printf '%s' "$service" | sed 's/\&/\&amp;/g; s/</\&lt;/g; s/>/\&gt;/g')
            cat > "$agent" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>Label</key><string>$label</string>
  <key>ProgramArguments</key><array><string>$escaped_service/ir</string><string>serve</string><string>--index-dir</string><string>lab01_corpus/data/native_index</string><string>--port</string><string>8000</string></array>
  <key>WorkingDirectory</key><string>$escaped_service</string>
  <key>RunAtLoad</key><true/>
  <key>KeepAlive</key><true/>
  <key>ThrottleInterval</key><integer>5</integer>
  <key>StandardOutPath</key><string>$escaped_service/server.stdout.log</string>
  <key>StandardErrorPath</key><string>$escaped_service/server.stderr.log</string>
</dict></plist>
EOF
            plutil -lint "$agent"
            launchctl bootstrap "$domain" "$agent"
        fi
        attempt=0
        while [ "$attempt" -lt 50 ]; do
            if curl --noproxy '*' -fsS http://127.0.0.1:8000/api/health 2>/dev/null | grep -q '"interface":"search"'; then
                printf 'Поиск: http://127.0.0.1:8000/\nЗакрытие Codex и терминала не остановит сервис.\n'
                exit 0
            fi
            sleep 0.1
            attempt=$((attempt + 1))
        done
        printf 'Сервис не ответил. Проверьте %s/server.stderr.log.\n' "$service" >&2
        exit 1
        ;;
    stop)
        launchctl bootout "$domain/$label"
        printf 'Сервис поиска остановлен.\n'
        ;;
    status)
        launchctl print "$domain/$label"
        ;;
    *)
        printf '%s\n' 'Запуск: ./sh/server.sh start | stop | status' >&2
        exit 2
        ;;
esac
