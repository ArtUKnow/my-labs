#include "text.h"
#include "../common/text_support.h"
#include <cmath>

namespace {
#include "frequency_table.h"
#include "frequency_sort.h"
#include "fitting.h"
int total, failed;
void check(const char *name, const char *input, const char *expected, const char *actual,
           bool good) {
    ++total;
    if (!good)
        ++failed;
    printf("\n[%s] %d. %s\n  Вход / параметры: %s\n  Ожидалось: %s\n  Получено: %s\n",
           good ? "OK" : "FAIL", total, name, input, expected, actual);
    fflush(stdout);
}
uint64_t frequency(Frequencies &table, const char *word) {
    size_t at = hash(word) & (table.capacity - 1);
    while (table.slots[at].key) {
        if (!strcmp(table.slots[at].key, word))
            return table.slots[at].count;
        at = (at + 1) & (table.capacity - 1);
    }
    return 0;
}
void add_word(const char *word, size_t, void *state) {
    ((Frequencies *)state)->add(word);
}
void count_case(const char *input, const char *word, uint64_t expected) {
    Frequencies table;
    ir_tokenize(std::vector<char>(input, input + strlen(input)), add_word, &table);
    uint64_t actual = frequency(table, word);
    char parameters[400], want[64], got[64];
    snprintf(parameters, sizeof parameters, "текст=\"%s\"; слово=\"%s\"", input, word);
    snprintf(want, sizeof want, "%llu", (unsigned long long)expected);
    snprintf(got, sizeof got, "%llu", (unsigned long long)actual);
    check("Частота после токенизации", parameters, want, got, actual == expected);
}
void fit_case(const char *name, uint64_t *counts, size_t size, double expected_s,
              double expected_c) {
    Entry entries[4];
    Entry *ranked[4];
    char input[256] = {}, want[128], actual[128];
    for (size_t i = 0; i < size; ++i) {
        entries[i] = Entry{NULL, counts[i]};
        ranked[i] = &entries[i];
        snprintf(input + strlen(input), sizeof input - strlen(input), "%s%llu", i ? ", " : "",
                 (unsigned long long)counts[i]);
    }
    ZipfFit fit = fit_distribution(ranked, size);
    snprintf(want, sizeof want, "s=%.6f; C=%.6f; log-MSE=0", expected_s, expected_c);
    snprintf(actual, sizeof actual, "s=%.6f; C=%.6f; log-MSE=%.9f", fit.exponent, fit.c, fit.error);
    check(name, size ? input : "пустое распределение", want, actual,
          fabs(fit.exponent - expected_s) < 1e-9 && fabs(fit.c - expected_c) < 1e-8 &&
              fabs(fit.error) < 1e-12 && std::isfinite(fit.error));
}
}

int ir_zipf_tests() {
    total = failed = 0;
    puts("ЛР5: реальные проверки частот, сортировки и закона Ципфа");
    count_case("", "dark", 0);
    count_case(".,!?", "dark", 0);
    count_case("Dark dark DARK matter", "dark", 3);
    count_case("Dark dark DARK matter", "matter", 1);
    count_case("РАКЕТА ракета ЁЖ ёж", "ракета", 2);
    count_case("РАКЕТА ракета ЁЖ ёж", "ёж", 2);
    count_case("3.14 3.14 1,25", "3.14", 2);
    count_case("one--two one-two", "one-two", 1);
    count_case("alpha beta", "missing", 0);
    Frequencies table;
    for (unsigned i = 0; i < 5000; ++i) {
        char key[32];
        snprintf(key, sizeof key, "word%u", i);
        table.add(key);
    }
    bool all_found = true;
    for (unsigned i = 0; i < 5000; ++i) {
        char key[32];
        snprintf(key, sizeof key, "word%u", i);
        all_found &= frequency(table, key) == 1;
    }
    char actual[128];
    snprintf(actual, sizeof actual, "термов=%zu; все найдены=%s", table.used,
             all_found ? "да" : "нет");
    check("Рост хеш-таблицы сохраняет записи", "5000 различных ключей, частота каждого 1",
          "термов=5000; все найдены=да", actual,
          table.used == 5000 && all_found && table.capacity > 2048);
    table.add("word123");
    snprintf(actual, sizeof actual, "частота=%llu; термов=%zu",
             (unsigned long long)frequency(table, "word123"), table.used);
    check("Повторный ключ не создаёт дубль", "повторно добавить word123", "частота=2; термов=5000",
          actual, frequency(table, "word123") == 2 && table.used == 5000);
    Entry a = {(char *)"alpha", 1}, b = {(char *)"beta", 4}, c = {(char *)"gamma", 2};
    Entry *ranked[] = {&a, &b, &c}, *temporary[3];
    merge_entries(ranked, temporary, 0, 3);
    snprintf(actual, sizeof actual, "%s:%llu, %s:%llu, %s:%llu", ranked[0]->key,
             (unsigned long long)ranked[0]->count, ranked[1]->key,
             (unsigned long long)ranked[1]->count, ranked[2]->key,
             (unsigned long long)ranked[2]->count);
    check("Ранги назначаются по убыванию частоты", "alpha:1, beta:4, gamma:2",
          "beta:4, gamma:2, alpha:1", actual,
          ranked[0] == &b && ranked[1] == &c && ranked[2] == &a);
    uint64_t classic[] = {120, 60, 40, 30}, constant[] = {7, 7, 7}, single[] = {8};
    fit_case("Точный закон C/r", classic, 4, 1, 120);
    fit_case("Постоянная частота: нулевой наклон", constant, 3, 0, 7);
    fit_case("Один термин: конечные параметры", single, 1, 1, 8);
    fit_case("Пустой словарь: без NaN", NULL, 0, 1, 0);
    printf("\nИтого: %d; успешно: %d; ошибок: %d\n", total, total - failed, failed);
    return failed ? 1 : 0;
}
