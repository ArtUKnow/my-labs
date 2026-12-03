#!/bin/sh

ask() {
    printf '\n  %s [%s]: ' "$1" "$2"
    if ! IFS= read -r answer; then exit 0; fi
    answer=${answer:-$2}
}

choose_preset() {
    lab=$1
    preset_count=100
    preset_mode='results'
    preset_text='Dark matter, СОЮЗ-2 3.14!'
    preset_words='run running study studies hope hoping ракеты ракетами'
    preset_term='matter'
    preset_query='dark matter'
    preset_limit=5
    title "$lab. Выбор запуска"
    panel_begin 'Пресеты'
    case "$lab" in
        1|3|5)
            box_row '1. Быстрый показ' '100 статей'
            box_row '2. Полный корпус' 'Все статьи'
            box_row '3. Свои параметры' 'Число статей и пример'
            box_row '5. Пересчитать заново' 'Игнорировать готовые результаты'
            ;;
        2)
            box_row '1. Проверка работы' '200 / 304 / обновление'
            box_row '2. Настоящая загрузка' '3 статьи'
            box_row '3. Свои параметры' 'Число статей для загрузки'
            ;;
        4)
            box_row '1. Типовые словоформы' 'Примеры и метрики'
            box_row '2. Русские словоформы' 'Падежи и окончания'
            box_row '3. Свои параметры' 'Слова через пробел'
            box_row '5. Повторная оценка качества' 'Три полных индекса'
            ;;
        7)
            box_row '1. Готовый полный индекс' 'Терм matter'
            box_row '2. Построить малый индекс' '100 статей'
            box_row '3. Свои параметры' 'Число статей и терм'
            box_row '5. Перестроить индекс' '100 статей, без сохранённого результата'
            ;;
        8)
            box_row '1. Открыть HTML в Chrome' 'Поиск и предпросмотр'
            box_row '2. Типовой запрос в терминале' 'dark matter'
            box_row '3. Свой запрос' 'Текст и число результатов'
            box_row '5. Сложный булев запрос' '(neutrino || quark) mass'
            ;;
    esac
    box_row '4. Проверки правильности' 'Автотесты'
    box_row '6. Посмотреть MongoDB' 'Default, готовые запросы, custom'
    box_row '0. Выйти'
    panel_end
    while :; do
        ask 'Номер пресета' 1
        case "$answer" in
            0) exit 0 ;;
            1|2|3|4) choice=$answer; break ;;
            5) if [ "$lab" != 2 ]; then choice=5; break; fi ;;
            6)
                IR_MONGO_LAB=$lab ./sh/mongo.sh --menu
                printf '\n  Вернулись к пресетам работы %s. Для выхода введите 0.\n' "$lab"
                continue
                ;;
        esac
        printf '  Выберите номер из меню.\n'
    done
    clear_console
    if [ "$choice" = 4 ]; then
        build_program
        mkdir -p "build/lab$lab"
        case "$lab" in
            2) ./lab02_crawler/start_mongodb.sh; test_command=test-crawler ;;
            3) test_command=test-tokenizer ;;
            4) test_command=test-stemmer ;;
            5) test_command=test-zipf ;;
            7) test_command=test-index ;;
            *) ./lab02_crawler/start_mongodb.sh; test_command=selftest ;;
        esac
        test_result "$test_command" "build/lab$lab/tests.txt"
        finish 'Выбранные проверки прошли; подробный результат сохранён.'
        exit 0
    fi
    case "$lab:$choice" in
        1:5|3:5|5:5) refresh=yes ;;
        7:5) preset_mode=build; refresh=yes ;;
        1:2|3:2|5:2) preset_count=0 ;;
        1:3|3:3|5:3)
            ask 'Сколько статей (0 — все)' 100
            check_count "$answer"; preset_count=$answer
            if [ "$lab" = 3 ]; then ask 'Текст для токенизации' "$preset_text"; preset_text=$answer; fi
            ;;
        2:2) preset_mode=crawl; preset_count=3 ;;
        2:3) ask 'Сколько статей загрузить (0 — все)' 3; check_count "$answer"; preset_mode=crawl; preset_count=$answer ;;
        4:2) preset_words='ракета ракеты ракетами машина машины машинами красивый красивые' ;;
        4:3) ask 'Слова через пробел' "$preset_words"; preset_words=$answer ;;
        4:5) preset_mode=evaluate ;;
        7:2) preset_mode=build ;;
        7:3)
            ask 'Число статей для нового индекса (0 — все)' 100
            check_count "$answer"; preset_count=$answer; preset_mode=build
            ask 'Слово для просмотра списка документов' matter; preset_term=$answer
            ;;
        8:1) preset_mode=web ;;
        8:2) preset_mode=cli ;;
        8:3)
            ask 'Поисковый запрос' 'dark matter'; preset_query=$answer; preset_mode=cli
            ask 'Сколько результатов показать' 5; check_count "$answer"; preset_limit=$answer
            ;;
        8:5) preset_mode=cli; preset_query='(neutrino || quark) mass' ;;
    esac
}

explain() {
    panel_begin 'Что делаем и почему'
    case "$1" in
        1) box_row 'Задача' 'Получить текст и измерить корпус'; box_row 'Решение' 'XML body без списка литературы' ;;
        2) box_row 'Задача' 'Скачать и обновлять документы'; box_row 'Решение' 'Очередь, ETag, SHA-256, четыре потока' ;;
        3) box_row 'Задача' 'Разбить текст на токены'; box_row 'Решение' 'UTF-8, нижний регистр, правила границ' ;;
        4) box_row 'Задача' 'Объединить разные словоформы'; box_row 'Решение' 'Одинаковые правила в индексе и запросе' ;;
        5) box_row 'Задача' 'Сравнить частоты с законом Ципфа'; box_row 'Решение' 'Своя хеш-таблица, сортировка, log-log' ;;
        7) box_row 'Задача' 'Связать термы с документами'; box_row 'Решение' 'Блоки, внешнее слияние, бинарный формат' ;;
        8) box_row 'Задача' 'Найти статьи по булевому выражению'; box_row 'Решение' 'Разбор запроса и операции со списками ID' ;;
    esac
    panel_end
}

finish() {
    panel_begin 'Итог'
    box_row "$1"
    box_row 'Статус выполнения' 'УСПЕШНО'
    panel_end
}
