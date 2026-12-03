#include "../common/mongo_corpus.h"
#include "text.h"
#include "text_input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

namespace {
int total = 0, failed = 0;
using Tokens = std::vector<std::vector<char>>;
void save_token(const char *text, size_t size, void *state) {
    Tokens &tokens = *(Tokens *)state;
    tokens.emplace_back(text, text + size);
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
void show_tokens(const Tokens &tokens) {
    putchar('[');
    for (size_t i = 0; i < tokens.size(); ++i) {
        if (i)
            printf(", ");
        show_string(tokens[i].data(), tokens[i].size());
    }
    putchar(']');
}
struct TokenTest {
    const char *input;
    std::vector<const char *> expected;
    const char *name;
    size_t length = SIZE_MAX;
};
void check_tokens(const std::vector<char> &input, const Tokens &actual, const TokenTest &test) {
    Tokens expected;
    for (const char *word : test.expected)
        expected.emplace_back(word, word + strlen(word));
    bool good = actual.size() == expected.size();
    for (size_t i = 0; good && i < actual.size(); ++i)
        good = actual[i] == expected[i];
    ++total;
    if (!good)
        ++failed;
    printf("  [%s] %s\n    Вход vector<char>: ", good ? "OK" : "ОШИБКА", test.name);
    show_string(input.data(), input.size());
    printf("\n    Ожидалось (%zu токенов): ", expected.size());
    show_tokens(expected);
    printf("\n    Получено (%zu токенов): ", actual.size());
    show_tokens(actual);
    putchar('\n');
}
std::vector<char> gzip_text(const char *input, size_t size) {
    z_stream stream = {};
    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 31, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        abort();
    std::vector<char> result(deflateBound(&stream, size));
    stream.next_in = (Bytef *)input;
    stream.avail_in = (uInt)size;
    stream.next_out = (Bytef *)result.data();
    stream.avail_out = (uInt)result.size();
    if (deflate(&stream, Z_FINISH) != Z_STREAM_END)
        abort();
    result.resize(stream.total_out);
    deflateEnd(&stream);
    return result;
}
void check_article(const std::vector<char> &gzip, const char *expected, size_t size,
                   bool expected_success, const char *name) {
    IrArticle article = {};
    article.gzip = (const unsigned char *)gzip.data();
    article.gzip_size = gzip.size();
    std::vector<char> actual = {'o', 'l', 'd'};
    bool success = ir_tokenizer_read_article(article, actual);
    bool good =
        success == expected_success && actual == std::vector<char>(expected, expected + size);
    ++total;
    if (!good)
        ++failed;
    printf("  [%s] %s\n    Ожидалось: ", good ? "OK" : "ОШИБКА", name);
    show_string(expected, size);
    printf("; чтение: %s\n    Получено: ", expected_success ? "успех" : "ошибка");
    show_string(actual.data(), actual.size());
    printf("; чтение: %s\n", success ? "успех" : "ошибка");
}
}

int ir_tokenizer_tests() {
    puts("\nЮнит-тесты: токенизация");
    total = failed = 0;
    const char invalid[] = {'a', (char)0xff, 'b'};
    const char incomplete[] = {'a', (char)0xd0};
    const char bounded[] = {'A', 'B', ' ', 'C', 'D'};
    const char zero[] = {'A', 0, 'B'};
    const char unchanged[] = "MiXeD ЁЖ";
    char long_word[4097];
    memset(long_word, 'a', 4096);
    long_word[4096] = 0;
    const TokenTest tests[] = {
        {"", {}, "Пустой текст"},
        {" \t\r\n ", {}, "Только пробелы и переводы строк"},
        {".,!?:;()[]{}---''", {}, "Только пунктуация"},
        {"Hello, WORLD!", {"hello", "world"}, "Пунктуация и нижний регистр"},
        {"РАКЕТА ЁЖ ёлка", {"ракета", "ёж", "ёлка"}, "Русские буквы и ё"},
        {"Dark matter! СОЮЗ-2 O’Neill 3.14 1,25 x.y ΑΒ ЁЖ", {"dark", "matter", "союз-2", "o’neill", "3.14", "1,25", "x", "y", "αβ", "ёж"}, "Смешанные алфавиты и десятичные числа"},
        {"foo-bar Союз-2 -start end-", {"foo-bar", "союз-2", "start", "end"}, "Внутренний дефис"},
        {"one--two", {"one", "two"}, "Два дефиса разделяют слова"},
        {"'quoted' a'b O’Neill", {"quoted", "a'b", "o’neill"}, "Кавычки и внутренний апостроф"},
        {"42 3.14 1,25 .5 6.", {"42", "3.14", "1,25", "5", "6"}, "Числа, десятичные разделители"},
        {"a.b c,d", {"a", "b", "c", "d"}, "Точка и запятая между буквами"},
        {"one\ttwo\nthree\r\nfour", {"one", "two", "three", "four"}, "Пробел, табуляция и новая строка"},
        {"ΑΒ Ω", {"αβ", "ω"}, "Греческий регистр"},
        {"中文 ١٢٣٫٤ e\xcc\x81", {"中文", "١٢٣", "٤", "e"}, "Китайские символы и арабские цифры"},
        {"42 m² x2", {"42", "m²", "x2"}, "Степени и обозначения"},
        {"İ", {"i\xcc\x87"}, "Unicode-преобразование с расширением"},
        {invalid, {"a", "b"}, "Повреждённый UTF-8 разделяет слова", sizeof(invalid)},
        {incomplete, {"a"}, "Незавершённый UTF-8 в конце", sizeof(incomplete)},
        {bounded, {"ab"}, "Соблюдается длина буфера", 2},
        {zero, {"a", "b"}, "Нулевой байт внутри буфера", sizeof(zero)},
        {unchanged, {"mixed", "ёж"}, "Входной текст сохраняется"},
        {long_word, {long_word}, "Длинный токен не обрезается"},
    };
    for (const TokenTest &test : tests) {
        size_t length = test.length == SIZE_MAX ? strlen(test.input) : test.length;
        const std::vector<char> input(test.input, test.input + length);
        Tokens tokens;
        ir_tokenize(input, save_token, &tokens);
        check_tokens(input, tokens, test);
    }
    bool preserved = !strcmp(unchanged, "MiXeD ЁЖ");
    ++total;
    if (!preserved)
        ++failed;
    printf("  [%s] Входная строка не изменена\n", preserved ? "OK" : "ОШИБКА");
    const std::vector<char> vector_input = {'H', 'I', ' ', char(0), 'X'};
    const std::vector<char> vector_before = vector_input;
    Tokens vector_result;
    ir_tokenize(vector_input, save_token, &vector_result);
    const Tokens expected_vector = {{'h', 'i'}, {'x'}};
    bool vector_ok = vector_result == expected_vector && vector_input == vector_before;
    ++total;
    if (!vector_ok)
        ++failed;
    printf("  [%s] vector<char>: без завершающего нуля, с внутренним нулём, вход не изменён\n",
           vector_ok ? "OK" : "ОШИБКА");
    printf("    Вход: ");
    show_string(vector_input.data(), vector_input.size());
    printf("\n    Ожидалось: ");
    show_tokens(expected_vector);
    printf("\n    Получено: ");
    show_tokens(vector_result);
    putchar('\n');
    std::vector<char> gzip = gzip_text("A\0B", 3);
    check_article(gzip, "A\0B", 3, true, "gzip распаковывается в vector<char> с внутренним нулём");
    gzip[gzip.size() - 8] ^= 1;
    check_article(gzip, "", 0, false, "Ошибка CRC отклоняется, неполный текст не возвращается");
    gzip = gzip_text("Hello", 5);
    gzip.pop_back();
    check_article(gzip, "", 0, false, "Оборванный gzip отклоняется");
    gzip = gzip_text("Hello", 5);
    gzip.push_back('x');
    check_article(gzip, "", 0, false, "Лишние байты после gzip отклоняются");
    gzip = gzip_text("", 0);
    check_article(gzip, "", 0, true, "Пустой gzip даёт пустой вектор");
    printf("Итого: %d; успешно: %d; ошибок: %d\n", total, total - failed, failed);
    return failed ? 1 : 0;
}

int ir_text_tests() {
    int tokenizer = ir_tokenizer_tests();
    int stemmer = ir_stemmer_tests();
    return tokenizer || stemmer ? 1 : 0;
}
