#include "server.h"
#include "server_parts.h"

using namespace web;

int ir_server_tests() {
    int errors = ir_quote_tests();
    Text decoded;
    if (!decode_url("dark+matter%20%26%26%20%CE%B1", strlen("dark+matter%20%26%26%20%CE%B1"),
                    decoded) ||
        strcmp(decoded.data, "dark matter && α"))
        ++errors;
    Text bad;
    if (decode_url("%00", 3, bad))
        ++errors;
    Text escaped;
    escape_html(escaped, "<a x=\"&\">'");
    if (strcmp(escaped.data, "&lt;a x=&quot;&amp;&quot;&gt;&#39;"))
        ++errors;
    Text query;
    uint64_t page = 0;
    if (!read_parameters("q=dark+matter&page=2", query, page) ||
        strcmp(query.data, "dark matter") || page != 2)
        ++errors;
    Text invalid;
    if (read_parameters("q=x&page=5bad", invalid, page))
        ++errors;
    Answer answer;
    if (!read_answer(
            "{\"count\":51,\"ids\":[1],\"documents\":[{\"id\":1,\"title\":\"A \\\"title\\\" "
            "\\u03b1 "
            "\\ud83d\\ude00\",\"url\":\"https://example.org/a?x=1&y=2\",\"journal\":\"J\"}]}",
            answer) ||
        answer.count != 51 || answer.size != 1 || !strstr(answer.documents[0].title.data, "α 😀"))
        ++errors;
    Text rendered;
    render(rendered, "<script>", 1, &answer, NULL);
    if (strstr(rendered.data, "<script>") || !strstr(rendered.data, "&lt;script&gt;") ||
        !strstr(rendered.data, "Следующие 50") || !strstr(rendered.data, "x=1&amp;y=2"))
        ++errors;
    Answer malformed;
    if (read_answer("{\"count\":1,\"documents\":[", malformed))
        ++errors;
    answer.documents[0].quote.add("A \"quote\" <script> & русский текст\n");
    answer.documents[0].quote_matches.add("quote русский");
    answer.documents[0].quote_error.add("Ошибка чтения");
    Text json_output;
    write_answer(json_output, answer, 2, NULL);
    Answer decoded_answer;
    if (!read_answer(json_output.data, decoded_answer) || decoded_answer.count != 51 ||
        decoded_answer.size != 1 ||
        strcmp(decoded_answer.documents[0].title.data, answer.documents[0].title.data) ||
        strcmp(decoded_answer.documents[0].quote.data, answer.documents[0].quote.data) ||
        strcmp(decoded_answer.documents[0].quote_matches.data, "quote русский") ||
        strcmp(decoded_answer.documents[0].quote_error.data, "Ошибка чтения") ||
        !strstr(json_output.data, "\"page\":2") || !strstr(json_output.data, "\"pages\":2"))
        ++errors;
    Text json_error;
    write_answer(json_error, malformed, 1, "Ошибка \"запроса\"\n");
    Answer decoded_error;
    if (!read_answer(json_error.data, decoded_error) ||
        strcmp(decoded_error.error.data, "Ошибка \"запроса\"\n"))
        ++errors;
    Text home;
    if (!read_home_page(home) || !strstr(home.data, "id=\"searchForm\"") ||
        !strstr(home.data, "/api/search"))
        ++errors;
    const char *invalid_ids[] = {"", "id=", "id=-1", "id=abc", "id=4294967296", "id=1&extra=x"};
    for (const char *parameters : invalid_ids) {
        Text invalid_article;
        if (article_preview(parameters, invalid_article) != 400 ||
            !strstr(invalid_article.data, "\"error\""))
            ++errors;
    }
    fprintf(stderr, "native HTTP helpers: %s (%d failures)\n", errors ? "FAILED" : "OK", errors);
    return errors;
}
