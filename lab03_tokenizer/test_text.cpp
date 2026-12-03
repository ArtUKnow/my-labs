#include "text.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
int total = 0, failed = 0;
void save_token(const char *text, size_t size, void *state) {
    char **result = (char **)state;
    size_t length = strlen(*result);
    char *memory = (char *)realloc(*result, length + size + 2);
    if (!memory)
        abort();
    *result = memory;
    if (length)
        memory[length++] = ' ';
    memcpy(memory + length, text, size);
    memory[length + size] = 0;
}
char *tokenize_string(const char *input, size_t length) {
    char *result = (char *)calloc(1, 1);
    if (!result)
        abort();
    const std::vector<char> text(input, input + length);
    ir_tokenize(text, save_token, &result);
    return result;
}
void show_string(const char *value, size_t length) {
    putchar('"');
    for (size_t i = 0; i < length; ++i) {
        unsigned char c = (unsigned char)value[i];
        if (c >= 128) {
            size_t bytes = c >= 0xc2 && c <= 0xdf   ? 2
                           : c >= 0xe0 && c <= 0xef ? 3
                           : c >= 0xf0 && c <= 0xf4 ? 4
                                                    : 0;
            bool valid = bytes && i + bytes <= length;
            for (size_t j = 1; valid && j < bytes; ++j)
                valid = ((unsigned char)value[i + j] & 0xc0) == 0x80;
            if (valid) {
                fwrite(value + i, 1, bytes, stdout);
                i += bytes - 1;
            } else
                printf("\\x%02x", c);
            continue;
        }
        if (c == '\n')
            printf("\\n");
        else if (c == '\r')
            printf("\\r");
        else if (c == '\t')
            printf("\\t");
        else if (!c)
            printf("\\0");
        else if (c == '"' || c == '\\') {
            putchar('\\');
            putchar(c);
        } else if (c < 32 || c == 0xff)
            printf("\\x%02x", c);
        else
            putchar(c);
    }
    putchar('"');
}
void check_tokens(const char *input, const char *expected, const char *name, size_t length) {
    char *actual = tokenize_string(input, length);
    bool good = !strcmp(actual, expected);
    ++total;
    if (!good)
        ++failed;
    printf("  [%s] %s\n    Вход: ", good ? "OK" : "ОШИБКА", name);
    show_string(input, length);
    printf("\n    Ожидалось: ");
    show_string(expected, strlen(expected));
    printf("\n    Получено: ");
    show_string(actual, strlen(actual));
    putchar('\n');
    free(actual);
}
void check_tokens(const char *input, const char *expected, const char *name) {
    check_tokens(input, expected, name, strlen(input));
}
}

int ir_tokenizer_tests() {
    puts("\nЮнит-тесты: токенизация");
    total = failed = 0;
    check_tokens("", "", "Пустой текст");
    check_tokens(" \t\r\n ", "", "Только пробелы и переводы строк");
    check_tokens(".,!?:;()[]{}---''", "", "Только пунктуация");
    check_tokens("Hello, WORLD!", "hello world", "Пунктуация и нижний регистр");
    check_tokens("РАКЕТА ЁЖ ёлка", "ракета ёж ёлка", "Русские буквы и ё");
    check_tokens("Dark matter! СОЮЗ-2 O’Neill 3.14 1,25 x.y ΑΒ ЁЖ",
                 "dark matter союз-2 o’neill 3.14 1,25 x y αβ ёж",
                 "Смешанные алфавиты и десятичные числа");
    check_tokens("foo-bar Союз-2 -start end-", "foo-bar союз-2 start end", "Внутренний дефис");
    check_tokens("one--two", "one two", "Два дефиса разделяют слова");
    check_tokens("'quoted' a'b O’Neill", "quoted a'b o’neill", "Кавычки и внутренний апостроф");
    check_tokens("42 3.14 1,25 .5 6.", "42 3.14 1,25 5 6", "Числа, десятичные разделители");
    check_tokens("a.b c,d", "a b c d", "Точка и запятая между буквами");
    check_tokens("one\ttwo\nthree\r\nfour", "one two three four",
                 "Пробел, табуляция и новая строка");
    check_tokens("ΑΒ Ω", "αβ ω", "Греческий регистр");
    check_tokens("中文 ١٢٣٫٤ e\xcc\x81", "中文 ١٢٣ ٤ e", "Китайские символы и арабские цифры");
    check_tokens("42 m² x2", "42 m² x2", "Степени и обозначения");
    check_tokens("İ", "i\xcc\x87", "Unicode-преобразование с расширением");
    const char invalid[] = {'a', (char)0xff, 'b'};
    check_tokens(invalid, "a b", "Повреждённый UTF-8 разделяет слова", sizeof(invalid));
    const char incomplete[] = {'a', (char)0xd0};
    check_tokens(incomplete, "a", "Незавершённый UTF-8 в конце", sizeof(incomplete));
    const char bounded[] = {'A', 'B', ' ', 'C', 'D'};
    check_tokens(bounded, "ab", "Соблюдается длина буфера", 2);
    const char zero[] = {'A', 0, 'B'};
    check_tokens(zero, "a b", "Нулевой байт внутри буфера", sizeof(zero));
    const char unchanged[] = "MiXeD ЁЖ";
    check_tokens(unchanged, "mixed ёж", "Входной текст сохраняется");
    bool preserved = !strcmp(unchanged, "MiXeD ЁЖ");
    ++total;
    if (!preserved)
        ++failed;
    printf("  [%s] Входная строка не изменена\n", preserved ? "OK" : "ОШИБКА");
    char long_word[4097];
    memset(long_word, 'a', 4096);
    long_word[4096] = 0;
    check_tokens(long_word, long_word, "Длинный токен не обрезается");
    const std::vector<char> vector_input = {'H', 'I', ' ', char(0), 'X'};
    const std::vector<char> vector_before = vector_input;
    char *vector_result = (char *)calloc(1, 1);
    if (!vector_result)
        abort();
    ir_tokenize(vector_input, save_token, &vector_result);
    bool vector_ok = !strcmp(vector_result, "hi x") && vector_input == vector_before;
    ++total;
    if (!vector_ok)
        ++failed;
    printf("  [%s] vector<char>: без завершающего нуля, с внутренним нулём, вход не изменён\n",
           vector_ok ? "OK" : "ОШИБКА");
    free(vector_result);
    printf("Итого: %d; успешно: %d; ошибок: %d\n", total, total - failed, failed);
    return failed ? 1 : 0;
}

int ir_text_tests() {
    int tokenizer = ir_tokenizer_tests();
    int stemmer = ir_stemmer_tests();
    return tokenizer || stemmer ? 1 : 0;
}
