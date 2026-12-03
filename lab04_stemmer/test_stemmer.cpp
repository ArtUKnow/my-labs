#include "text.h"
#include <stdio.h>
#include <string.h>

namespace {
int total = 0, failed = 0;
void result(const char *name, bool good, const char *expected, const char *actual) {
    ++total;
    if (!good)
        ++failed;
    printf("  [%s] %s\n    Ожидалось: \"%s\"\n    Получено: \"%s\"\n", good ? "OK" : "ОШИБКА", name,
           expected, actual);
}
void check_stem(const char *input, const char *expected, const char *name) {
    unsigned char storage[272];
    memset(storage, 0xa5, sizeof(storage));
    char *actual = (char *)storage + 8;
    strcpy(actual, input);
    ir_stem(actual);
    printf("    Вход: \"%s\"\n", input);
    result(name, !strcmp(actual, expected), expected, actual);
    bool protected_bytes = true;
    for (size_t i = 0; i < 8; ++i)
        protected_bytes = protected_bytes && storage[i] == 0xa5 && storage[264 + i] == 0xa5;
    ++total;
    if (!protected_bytes)
        ++failed;
    printf("  [%s] Границы буфера\n", protected_bytes ? "OK" : "ОШИБКА");
}
void check_lemma(const char *input, const char *expected, const char *name) {
    char actual[256];
    strcpy(actual, input);
    ir_lemma(actual);
    printf("    Вход: \"%s\"\n", input);
    result(name, !strcmp(actual, expected), expected, actual);
}
}

int ir_stemmer_tests() {
    puts("\nЮнит-тесты: стемминг");
    total = failed = 0;
    check_stem("", "", "Пустое слово");
    check_stem("а", "а", "Одна буква");
    check_stem("ббб", "ббб", "Нет русских гласных");
    check_stem("ракеты", "ракет", "Русское множественное число");
    check_stem("РАКЕТЫ", "ракет", "Русское слово в верхнем регистре");
    check_stem("спутников", "спутник", "Русский родительный падеж");
    check_stem("машинами", "машин", "Русское творительное окончание");
    check_stem("красивый", "красив", "Русское прилагательное");
    check_stem("ЁЛКИ", "елк", "Нормализация ё");
    check_stem("ПОЛЁТЫ", "полет", "Регистр и ё вместе");
    check_stem("sky", "sky", "Короткое английское слово");
    check_stem("particles", "particle", "Английское множественное число");
    check_stem("PARTICLES", "particle", "Английское слово в верхнем регистре");
    check_stem("glass", "glass", "Окончание ss не удаляется");
    check_stem("classes", "class", "Окончание sses");
    check_stem("studies", "studi", "Окончание ies");
    check_stem("running", "run", "Удаление ing и удвоенной согласной");
    check_stem("playing", "plai", "Окончание ing и согласованная обработка y");
    check_stem("enjoyed", "enjoi", "Окончание ed и согласованная обработка y");
    check_stem("happily", "happi", "Окончание ly");
    check_stem("kindness", "kind", "Окончание ness");
    check_stem("agreement", "agree", "Окончание ment");
    check_stem("field", "field", "Слово без подходящего окончания");
    check_stem("12345", "12345", "Число не изменяется");
    check_stem("study", "studi", "study и studies имеют общую основу");
    check_stem("theory", "theori", "Основа theory");
    check_stem("theories", "theori", "Основа theories совпадает с theory");
    check_stem("run", "run", "Основа run совпадает с running");
    check_stem("hop", "hop", "Короткая основа hop");
    check_stem("hopping", "hop", "Удвоенная согласная после ing");
    check_stem("hope", "hope", "Основа hope");
    check_stem("hoping", "hope", "Восстановление немой e");
    check_stem("make", "make", "Основа make");
    check_stem("making", "make", "making и make имеют общую основу");
    check_stem("take", "take", "Основа take");
    check_stem("taking", "take", "taking и take имеют общую основу");
    check_stem("feed", "feed", "eed без достаточной основы сохраняется");
    check_stem("agreed", "agree", "eed после основы сокращается до ee");
    check_stem("play", "plai", "play и playing имеют общую основу");
    check_stem("enjoy", "enjoi", "enjoy и enjoyed имеют общую основу");
    puts("\nДополнительные тесты: лемматизация");
    check_lemma("went", "go", "Неправильный глагол");
    check_lemma("children", "child", "Неправильное множественное число");
    check_lemma("studies", "study", "Восстановление y");
    check_lemma("running", "run", "Лемма отличается от основы");
    check_lemma("particles", "particle", "Единственное число");
    check_lemma("physics", "physics", "Исключение physics");
    char expanded[64];
    bool good = ir_lemma_copy("has", expanded, sizeof(expanded));
    result("Расширяющаяся английская лемма", good && !strcmp(expanded, "have"), "have",
           good ? expanded : "ошибка");
    good = ir_lemma_copy("ДЕТИ", expanded, sizeof(expanded));
    result("Расширяющаяся русская лемма", good && !strcmp(expanded, "ребенок"), "ребенок",
           good ? expanded : "ошибка");
    char exact[5] = {};
    good = ir_lemma_copy("has", exact, sizeof(exact));
    result("Буфер ровно по размеру результата", good && !strcmp(exact, "have"), "have",
           good ? exact : "ошибка");
    char small[4] = {'x', 'x', 'x', 0};
    good = ir_lemma_copy("has", small, sizeof(small));
    result("Маленький буфер: отказ без записи", !good && !strcmp(small, "xxx"), "xxx", small);
    printf("Итого: %d; успешно: %d; ошибок: %d\n", total, total - failed, failed);
    return failed ? 1 : 0;
}
