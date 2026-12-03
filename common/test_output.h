#ifndef IR_TEST_OUTPUT_H
#define IR_TEST_OUTPUT_H
#include <stdio.h>
#include <string.h>
namespace test_output {
inline void value(const char *text) {
    if (!text) {
        fputs("<нет результата>", stdout);
        return;
    }
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p == '\n') fputs("\\n", stdout);
        else if (*p == '\r') fputs("\\r", stdout);
        else if (*p == '\t') fputs("\\t", stdout);
        else if (*p == '"' || *p == '\\') { putchar('\\'); putchar(*p); }
        else if (*p < 32) printf("\\x%02x", *p);
        else putchar(*p);
    }
    putchar('"');
}
struct Report {
    int total = 0, failed = 0;
    void begin(const char *name) {
        total = failed = 0;
        printf("\nТесты: %s\n", name);
    }
    void check(const char *name, const char *input, const char *expected, const char *actual,
               bool good) {
        ++total;
        if (!good) ++failed;
        printf("\n[%s] %d. %s\n  Вход / параметры: ", good ? "OK" : "ОШИБКА", total, name);
        value(input);
        fputs("\n  Ожидалось: ", stdout); value(expected);
        fputs("\n  Получено: ", stdout); value(actual);
        putchar('\n'); fflush(stdout);
    }
    void text(const char *name, const char *input, const char *expected, const char *actual) {
        check(name, input, expected, actual, actual && !strcmp(expected, actual));
    }
    void number(const char *name, const char *input, long long expected, long long actual) {
        char want[32], got[32];
        snprintf(want, sizeof want, "%lld", expected);
        snprintf(got, sizeof got, "%lld", actual);
        check(name, input, want, got, expected == actual);
    }
    int finish() const {
        printf("\nИтого: %d; успешно: %d; ошибок: %d\n", total, total - failed, failed);
        fflush(stdout);
        return failed ? 1 : 0;
    }
};
}
#endif
