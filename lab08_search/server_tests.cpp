#include "server.h"
#include "server_parts.h"
#include "../common/test_output.h"

using namespace web;

int ir_server_tests() {
    int quote_errors = ir_quote_tests();
    test_output::Report report;
    report.begin("8. HTTP, параметры поиска и JSON");
    struct UrlTest { const char *input, *expected; bool valid; };
    const UrlTest url_tests[] = {
        {"dark+matter%20%26%26%20%CE%B1", "dark matter && α", true},
        {"%00", "", false},
        {"%0A", "", false},
        {"%0D", "", false},
        {"%GG", "", false},
        {"%2", "", false}
    };
    for (const UrlTest &test : url_tests) {
        Text actual;
        bool valid = decode_url(test.input, strlen(test.input), actual);
        report.check("Декодирование URL", test.input, test.valid ? test.expected : "отказ",
                     valid ? actual.data : "отказ",
                     valid == test.valid && (!valid || !strcmp(actual.data, test.expected)));
    }
    Text escaped;
    escape_html(escaped, "<a x=\"&\">'");
    report.text("Экранирование HTML", "<a x=\"&\">'", "&lt;a x=&quot;&amp;&quot;&gt;&#39;", escaped.data);
    struct ParameterTest { const char *input, *query; uint64_t page; bool valid; };
    const ParameterTest parameter_tests[] = {
        {"q=dark+matter&page=2", "dark matter", 2, true},
        {"q=neutrino", "neutrino", 1, true},
        {"q=x&page=5bad", "", 0, false},
        {"q=x&page=0", "", 0, false},
        {"q=x&page=-1", "", 0, false}
    };
    for (const ParameterTest &test : parameter_tests) {
        Text query;
        uint64_t page = 0;
        bool valid = read_parameters(test.input, query, page);
        char expected[128], actual[128];
        if (test.valid)
            snprintf(expected, sizeof expected, "q=%s; page=%llu", test.query, (unsigned long long)test.page);
        else
            strcpy(expected, "отказ");
        if (valid)
            snprintf(actual, sizeof actual, "q=%s; page=%llu", query.data, (unsigned long long)page);
        else
            strcpy(actual, "отказ");
        report.text("Параметры запроса и страницы", test.input, expected, actual);
    }
    const char *json = "{\"count\":51,\"ids\":[1],\"documents\":[{\"id\":1,\"title\":\"A \\\"title\\\" "
                       "\\u03b1 \\ud83d\\ude00\",\"url\":\"https://example.org/a?x=1&y=2\",\"journal\":\"J\"}]}";
    Answer answer;
    bool valid = read_answer(json, answer);
    report.number("Чтение корректного JSON", json, 1, valid);
    report.number("Полное количество результатов", json, 51, (long long)answer.count);
    report.number("Количество документов на странице", json, 1, (long long)answer.size);
    report.text("Unicode и кавычки в заголовке", json, "A \"title\" α 😀", answer.documents[0].title.data);
    Text rendered;
    render(rendered, "<script>", 1, &answer, NULL);
    report.number("HTML не содержит исполняемый запрос", "запрос=<script>", 0,
                  strstr(rendered.data, "<script>") != NULL);
    report.number("Запрос экранирован в форме", "запрос=<script>", 1,
                  strstr(rendered.data, "&lt;script&gt;") != NULL);
    report.number("Есть переход на следующую страницу", "найдено=51; page=1; размер страницы=50", 1,
                  strstr(rendered.data, "Следующие 50") != NULL);
    report.number("Амперсанд ссылки экранирован", "url=https://example.org/a?x=1&y=2", 1,
                  strstr(rendered.data, "x=1&amp;y=2") != NULL);
    Answer malformed;
    valid = read_answer("{\"count\":1,\"documents\":[", malformed);
    report.number("Оборванный JSON отклоняется", "{\"count\":1,\"documents\":[", 0, valid);
    answer.documents[0].quote.add("A \"quote\" <script> & русский текст\n");
    answer.documents[0].quote_matches.add("quote русский");
    answer.documents[0].quote_error.add("Ошибка чтения");
    Text json_output;
    write_answer(json_output, answer, 2, NULL);
    Answer decoded;
    valid = read_answer(json_output.data, decoded);
    report.number("Чтение JSON после сериализации", json_output.data, 1, valid);
    report.number("Сохранение полного количества результатов", "сериализация и повторное чтение; count=51", 51, (long long)decoded.count);
    report.number("Сохранение размера страницы", "сериализация и повторное чтение; documents=1", 1, (long long)decoded.size);
    report.text("Сохранение заголовка", "сериализация и повторное чтение", answer.documents[0].title.data, decoded.documents[0].title.data);
    report.text("Сохранение полной цитаты", "сериализация и повторное чтение", answer.documents[0].quote.data, decoded.documents[0].quote.data);
    report.text("Сохранение совпавших слов", "сериализация и повторное чтение", "quote русский", decoded.documents[0].quote_matches.data);
    report.text("Сохранение ошибки цитаты", "сериализация и повторное чтение", "Ошибка чтения", decoded.documents[0].quote_error.data);
    report.check("Номер и число страниц в JSON", "count=51; page=2; размер страницы=50",
                 "page=2; pages=2", json_output.data,
                 strstr(json_output.data, "\"page\":2") && strstr(json_output.data, "\"pages\":2"));
    Text json_error;
    write_answer(json_error, malformed, 1, "Ошибка \"запроса\"\n");
    Answer decoded_error;
    valid = read_answer(json_error.data, decoded_error);
    report.check("Передача текста ошибки через JSON", "Ошибка \"запроса\"\n",
                 "Ошибка \"запроса\"\n", decoded_error.error.data,
                 valid && !strcmp(decoded_error.error.data, "Ошибка \"запроса\"\n"));
    Text home;
    valid = read_home_page(home);
    char actual[128];
    snprintf(actual, sizeof actual, "чтение=%d; форма=%d; API=%d", valid,
             strstr(home.data, "id=\"searchForm\"") != NULL, strstr(home.data, "/api/search") != NULL);
    report.text("HTML-форма использует поисковый API", "lab08_search/index.html",
                "чтение=1; форма=1; API=1", actual);
    const char *invalid_ids[] = {"", "id=", "id=-1", "id=abc", "id=4294967296", "id=1&extra=x"};
    for (const char *parameters : invalid_ids) {
        Text body;
        int status = article_preview(parameters, body);
        snprintf(actual, sizeof actual, "HTTP=%d; есть error=%d", status, strstr(body.data, "\"error\"") != NULL);
        report.text("Некорректный ID статьи отклоняется", parameters, "HTTP=400; есть error=1", actual);
    }
    return report.finish() || quote_errors ? 1 : 0;
}
