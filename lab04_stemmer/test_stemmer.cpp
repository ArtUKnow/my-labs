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
struct WordTest {
    const char *input;
    const char *expected;
    const char *name;
};
void check_word(const char *actual, const WordTest &test) {
    printf("    Вход: \"%s\"\n", test.input);
    result(test.name, !strcmp(actual, test.expected), test.expected, actual);
}
}

int ir_stemmer_tests() {
    puts("\nЮнит-тесты: стемминг");
    total = failed = 0;
    const WordTest stem_tests[] = {
        {"", "", "Пустое слово"},
        {"а", "а", "Одна буква"},
        {"ббб", "ббб", "Нет русских гласных"},
        {"ракеты", "ракет", "Русское множественное число"},
        {"РАКЕТЫ", "ракет", "Русское слово в верхнем регистре"},
        {"спутников", "спутник", "Русский родительный падеж"},
        {"машинами", "машин", "Русское творительное окончание"},
        {"красивый", "красив", "Русское прилагательное"},
        {"ЁЛКИ", "елк", "Нормализация ё"},
        {"ПОЛЁТЫ", "полет", "Регистр и ё вместе"},
        {"sky", "sky", "Короткое английское слово"},
        {"particles", "particl", "Портер: множественное число и конечная e"},
        {"PARTICLES", "particl", "Портер: слово в верхнем регистре"},
        {"glass", "glass", "Окончание ss не удаляется"},
        {"classes", "class", "Окончание sses"},
        {"studies", "studi", "Окончание ies"},
        {"running", "run", "Удаление ing и удвоенной согласной"},
        {"playing", "plai", "Окончание ing и согласованная обработка y"},
        {"enjoyed", "enjoi", "Окончание ed и согласованная обработка y"},
        {"happily", "happili", "Портер: ly не удаляется произвольно"},
        {"kindness", "kind", "Окончание ness"},
        {"agreement", "agreement", "Портер: ment сохраняется при недостаточной мере"},
        {"field", "field", "Слово без подходящего окончания"},
        {"12345", "12345", "Число не изменяется"},
        {"study", "studi", "study и studies имеют общую основу"},
        {"theory", "theori", "Основа theory"},
        {"theories", "theori", "Основа theories совпадает с theory"},
        {"run", "run", "Основа run совпадает с running"},
        {"hop", "hop", "Короткая основа hop"},
        {"hopping", "hop", "Удвоенная согласная после ing"},
        {"hope", "hope", "Основа hope"},
        {"hoping", "hope", "Восстановление немой e"},
        {"make", "make", "Основа make"},
        {"making", "make", "making и make имеют общую основу"},
        {"take", "take", "Основа take"},
        {"taking", "take", "taking и take имеют общую основу"},
        {"feed", "feed", "eed без достаточной основы сохраняется"},
        {"agreed", "agre", "Портер: eed и удаление конечной e"},
        {"play", "plai", "play и playing имеют общую основу"},
        {"enjoy", "enjoi", "enjoy и enjoyed имеют общую основу"},
    };
    for (const WordTest &test : stem_tests) {
        unsigned char storage[272];
        memset(storage, 0xa5, sizeof(storage));
        char *actual = (char *)storage + 8;
        strcpy(actual, test.input);
        ir_stem(actual);
        check_word(actual, test);
        bool protected_bytes = true;
        for (size_t i = 0; i < 8; ++i)
            protected_bytes = protected_bytes && storage[i] == 0xa5 && storage[264 + i] == 0xa5;
        ++total;
        if (!protected_bytes)
            ++failed;
        printf("  [%s] Границы буфера\n", protected_bytes ? "OK" : "ОШИБКА");
    }
    puts("\nДополнительные тесты: лемматизация");
    const WordTest lemma_tests[] = {
        {"went", "go", "Неправильный глагол"},
        {"children", "child", "Неправильное множественное число"},
        {"studies", "study", "Восстановление y"},
        {"running", "run", "Лемма отличается от основы"},
        {"particles", "particle", "Единственное число"},
        {"physics", "physics", "Исключение physics"},
    };
    for (const WordTest &test : lemma_tests) {
        char actual[256];
        strcpy(actual, test.input);
        ir_lemma(actual);
        check_word(actual, test);
    }
    const WordTest dictionary_tests[] = {
        {"matrices", "matrix", "WordNet: матрицы"},
        {"NUCLEI", "nucleus", "WordNet: ядра и верхний регистр"},
        {"indices", "index", "WordNet: индексы"},
        {"analyses", "analysis", "WordNet: анализы"},
        {"spectra", "spectrum", "WordNet: спектры"},
        {"criteria", "criterion", "WordNet: критерии"},
        {"phenomena", "phenomenon", "WordNet: явления"},
        {"data", "datum", "WordNet: расширяющаяся лемма"},
        {"geese", "goose", "WordNet: нерегулярное множественное число"},
        {"teeth", "tooth", "WordNet: чередование гласных"},
        {"written", "write", "WordNet: причастие"},
        {"took", "take", "WordNet: прошедшее время"},
        {"ran", "run", "WordNet: короткая форма"},
        {"axes", "axes", "WordNet: несколько лемм — сохраняем форму"},
        {"bases", "bases", "WordNet: неоднозначное существительное"},
        {"best", "best", "WordNet: неоднозначность частей речи"},
        {"unknownxyz", "unknownxyz", "Неизвестное слово сохраняется"}
    };
    for (const WordTest &test : dictionary_tests) {
        char actual[256] = {};
        bool success = ir_lemma_copy(test.input, actual, sizeof(actual));
        printf("    Вход: \"%s\"\n", test.input);
        result(test.name, success && !strcmp(actual, test.expected), test.expected, actual);
    }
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
    char original[] = "data";
    ir_lemma(original);
    result("Лемма длиннее входа: in-place не выходит за границы", !strcmp(original, "data"),
           "data", original);
    char short_word[5] = "keep";
    good = ir_lemma_copy("data", short_word, sizeof(short_word));
    result("Словарная лемма: малый буфер без записи", !good && !strcmp(short_word, "keep"),
           "keep", short_word);
    printf("Итого: %d; успешно: %d; ошибок: %d\n", total, total - failed, failed);
    return failed ? 1 : 0;
}
