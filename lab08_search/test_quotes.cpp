#include "index.h"
#include "text.h"
#include "mongo_corpus.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace {
#include "../lab07_index/index_io.h"
#include "../lab07_index/normalization.h"
#include "search_quote.h"
}
int ir_quote_tests() {
    struct Test {
        const char *name, *query, *second, *body, *expected;
        int mode;
        bool later;
    };
    const Test tests[] = {
        {"Контекст вместо начала статьи", "dark", "", "Here is dark matter.", "dark", 0, true},
        {"Стемминг в цитате", "run", "", "Particles running freely.", "running", 1, true},
        {"Оба терма в одном фрагменте", "dark", "matter", "Here is dark matter.", "dark matter", 1, true},
        {"Русский текст", "ракет", "", "Развитие ракетами не ограничивается.", "ракетами", 1, true},
        {"Дефисное слово", "dark", "", "A dark-matter model.", "dark-matter", 1, true},
        {"Запрос без положительных термов", "", "", "Начало статьи.", "Unrelated", 1, false},
        {"Терм только в метаданных", "absent", "", "An unrelated article.", "Unrelated", 1, false}
    };
    int errors = 0;
    for (const Test &test : tests) {
        char body[2048] = "";
        for (int i = 0; i < 60; ++i)
            strcat(body, "Unrelated text. ");
        strcat(body, test.body);
        QuoteWords words(test.mode);
        if (*test.query)
            words.add(test.query);
        if (*test.second)
            words.add(test.second);
        size_t start, end;
        quote_range(body, strlen(body), words, start, end);
        char *quote = duplicate(body + start, end - start);
        bool good = strstr(quote, test.expected) && start < end && end <= strlen(body) &&
                    ((start > 0) == test.later) && quote[strlen(quote) - 1] == '.';
        QuoteMatch match(words);
        ir_tokenize(std::vector<char>(quote, quote + end - start), match_quote_token, &match);
        if (test.later)
            good = good && match.count == words.terms.length && match.matches.length;
        if (!good) {
            fprintf(stderr, "[FAIL] Цитаты: %s\n", test.name);
            ++errors;
        }
        free(quote);
    }
    fprintf(stderr, "Цитаты: %zu проверок, ошибок: %d\n", sizeof tests / sizeof *tests, errors);
    return errors;
}
