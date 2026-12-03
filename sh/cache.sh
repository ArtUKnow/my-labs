#!/bin/sh

corpus_signature() {
    printf '  Проверяю, изменился ли корпус…\n' >&2
    signature=$(mongosh "$corpus" --quiet --eval '
        const result = db.runCommand({dbHash: 1, collections: ["articles"], maxTimeMS: 30000});
        if (!result.ok || !result.collections || !result.collections.articles)
            throw Error("Не удалось проверить состояние корпуса");
        print(result.collections.articles);
    ')
    case "$signature" in
        ''|*[!a-f0-9]*) printf '%s\n' 'Не удалось получить контрольную сумму корпуса.' >&2; return 1 ;;
    esac
    if [ "${#signature}" -ne 32 ]; then return 1; fi
    printf '%s\n' "$signature"
}

cached_run() {
    cache_name=$1
    dependency=$2
    output_files=$3
    shift 3
    lemma_dictionary=${IR_LEMMA_DICTIONARY:-lab04_stemmer/lemma_exceptions.txt}
    if [ ! -r "$lemma_dictionary" ]; then
        printf 'Не удалось прочитать словарь лемм: %s\n' "$lemma_dictionary" >&2
        return 1
    fi
    cache_key=$({
        printf '%s\000' 'cache-v1' "$dependency" "$output_files" "$@"
        LC_ALL=C shasum -a 256 build/ir
        LC_ALL=C shasum -a 256 "$lemma_dictionary"
    } | LC_ALL=C shasum -a 256 | awk '{print $1}')
    entry="build/cache/$cache_name/$cache_key"
    if [ "${refresh:-no}" != yes ] && [ -f "$entry/checksums" ]; then
        if (cd "$entry" && LC_ALL=C shasum -a 256 -c checksums) > /dev/null 2>&1; then
            position=0
            for output_file in $output_files; do
                position=$((position + 1))
                mkdir -p "$(dirname "$output_file")"
                if ! cmp -s "$entry/$position" "$output_file"; then
                    cp "$entry/$position" "$output_file"
                fi
            done
            printf '%s  Готовый результат: данные и параметры не изменились.%s\n' "$green" "$reset"
            return 0
        fi
        printf '  Сохранённый результат повреждён. Пересчитываю.\n'
    fi
    run "$@"
    if [ "${corpus_version:-}" != "" ]; then
        after=$(corpus_signature)
        if [ "$after" != "$corpus_version" ]; then
            printf '%s\n' 'Корпус изменился во время расчёта. Результат не сохранён; повторите запуск.' >&2
            return 1
        fi
    fi
    mkdir -p "$entry"
    position=0
    for output_file in $output_files; do
        if [ ! -s "$output_file" ]; then
            printf 'Нет результата расчёта: %s\n' "$output_file" >&2
            return 1
        fi
        position=$((position + 1))
        cp "$output_file" "$entry/$position"
    done
    (cd "$entry" && LC_ALL=C shasum -a 256 [0-9]*) > "$entry/checksums.tmp"
    mv "$entry/checksums.tmp" "$entry/checksums"
}

cached_corpus() {
    if [ "${corpus_version:-}" = "" ]; then corpus_version=$(corpus_signature); fi
    name=$1
    files=$2
    shift 2
    cached_run "$name" "$corpus_version" "$files" "$@"
}
