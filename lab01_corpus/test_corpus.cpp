#include "corpus.h"
#include "table.h"
#include "../common/test_output.h"

int ir_corpus_tests() {
    test_output::Report report;
    report.begin("1. Поля и записи документов");
    struct FieldTest { const char *name, *input, *expected; };
    const FieldTest fields[] = {
        {"Пустое поле", "", ""},
        {"Обычное название", "Dark matter", "Dark matter"},
        {"Внешние кавычки", "\"Dark matter\"", "Dark matter"},
        {"Удвоенная кавычка внутри поля", "\"a\"\"b\"", "a\"b"},
        {"Кавычки без содержимого", "\"\"", ""},
        {"Русское название", "\"Тёмная материя\"", "Тёмная материя"},
        {"Одинокая кавычка сохраняется", "\"", "\""}
    };
    for (const FieldTest &test : fields) {
        char *actual = corpus_table::copy_field(test.input, strlen(test.input));
        corpus_table::clean_field(actual);
        report.text(test.name, test.input, test.expected, actual);
        free(actual);
    }
    struct RowTest { const char *name, *input; int fields; const char *last; };
    const RowTest rows[] = {
        {"Поля отделяются табуляцией", "0\tarticle.xml\tTitle\n", 3, "Title"},
        {"Пустое последнее поле сохраняется", "0\tTitle\t\n", 3, ""},
        {"Перевод строки Windows убирается", "0\tTitle\r\n", 2, "Title"},
        {"Последняя строка без перевода", "0\tTitle", 2, "Title"},
        {"UTF-8 сохраняется", "0\tСтатья о частицах\n", 2, "Статья о частицах"}
    };
    for (const RowTest &test : rows) {
        FILE *file = tmpfile();
        if (!file) {
            report.check(test.name, test.input, "временный поток создан", "ошибка tmpfile", false);
            continue;
        }
        bool written = fputs(test.input, file) >= 0;
        rewind(file);
        corpus_table::Row actual;
        bool read = actual.read(file);
        char wanted[256], got[256];
        snprintf(wanted, sizeof wanted, "полей=%d; последнее=%s", test.fields, test.last);
        snprintf(got, sizeof got, "полей=%d; последнее=%s", actual.count,
                 actual.count ? actual.fields[actual.count - 1] : "<нет>");
        report.check(test.name, test.input, wanted, got,
                     written && read && actual.count == test.fields &&
                     !strcmp(actual.fields[actual.count - 1], test.last));
        bool more = actual.read(file);
        report.check("Конец потока", test.input, "записей больше нет", more ? "есть запись" : "записей больше нет",
                     !more && !ferror(file));
        fclose(file);
    }
    return report.finish();
}
