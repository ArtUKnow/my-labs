#include "index.h"
#include "../common/test_output.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

namespace {
test_output::Report report;
const char *current_mode = "raw";
const char *current_input = "";
void expect(bool good, const char *message) {
    report.check(message, current_input, "условие выполнено", good ? "условие выполнено" : "условие нарушено", good);
}
void gzip_text(const char *path, const char *text) {
    gzFile file = gzopen(path, "wb");
    int written = file ? gzwrite(file, text, (unsigned)strlen(text)) : -1;
    int closed = file ? gzclose(file) : Z_ERRNO;
    char expected[96], actual[96];
    snprintf(expected, sizeof expected, "записано=%zu байт; закрытие=0", strlen(text));
    snprintf(actual, sizeof actual, "записано=%d байт; закрытие=%d", written, closed);
    report.check("Подготовка тестового документа", text, expected, actual,
                 file && written == (int)strlen(text) && closed == Z_OK);
}
char *search_capture(const char *directory, const char *queries, int &status,
                     const char *offset = 0, const char *limit = 0, const char *order = 0) {
    FILE *input = tmpfile();
    FILE *output = tmpfile();
    if (!input || !output) {
        expect(false, "temporary search streams");
        return 0;
    }
    fputs(queries, input);
    rewind(input);
    fflush(stdout);
    int saved_in = dup(STDIN_FILENO), saved_out = dup(STDOUT_FILENO);
    dup2(fileno(input), STDIN_FILENO);
    dup2(fileno(output), STDOUT_FILENO);
    clearerr(stdin);
    char *args[10] = {(char *)"search", (char *)directory, (char *)"--json"};
    int count = 3;
    if (offset) {
        args[count++] = (char *)"--offset";
        args[count++] = (char *)offset;
    }
    if (limit) {
        args[count++] = (char *)"--limit";
        args[count++] = (char *)limit;
    }
    if (order) {
        args[count++] = (char *)"--order";
        args[count++] = (char *)order;
    }
    status = ir_search_main(count, args);
    fflush(stdout);
    dup2(saved_in, STDIN_FILENO);
    dup2(saved_out, STDOUT_FILENO);
    close(saved_in);
    close(saved_out);
    clearerr(stdin);
    fseek(output, 0, SEEK_END);
    long length = ftell(output);
    rewind(output);
    char *text = (char *)malloc((size_t)length + 1);
    if (text) {
        expect(fread(text, 1, (size_t)length, output) == (size_t)length, "read search output");
        text[length] = 0;
    }
    fclose(input);
    fclose(output);
    return text;
}
void check_query(const char *directory, const char *query, const char *expected) {
    int status = 0;
    char *output = search_capture(directory, query, status);
    const char *ids = output ? strstr(output, "\"ids\":[") : NULL;
    const char *end = ids ? strchr(ids, ']') : NULL;
    char actual[512], wanted[512], parameters[2048];
    snprintf(actual, sizeof actual, "код=%d; %.*s", status, end ? (int)(end - ids + 1) : 0,
             ids ? ids : "");
    snprintf(wanted, sizeof wanted, "код=0; %s", expected);
    snprintf(parameters, sizeof parameters, "режим=%s; запрос=%s", current_mode, query);
    report.text("Поиск по построенному индексу", parameters, wanted, actual);
    free(output);
}
int build_case(char **args, const char *name) {
    current_mode = args[3];
    char parameters[128];
    snprintf(parameters, sizeof parameters, "режим=%s; лимит блока=%s; документов=4", args[3], args[4]);
    int status = ir_index_main(5, args);
    report.number(name, parameters, 0, status);
    return status;
}

}
int ir_index_tests() {
    report.begin("7/8. Построение индекса и булев поиск");
    current_mode = "raw";
    current_input = "создание временного набора из четырёх документов";
    char folder[] = "/tmp/ir-index-tests-XXXXXX";
    char *root = mkdtemp(folder);
    if (!root) {
        fprintf(stderr, "cannot create index test folder\n");
        return 1;
    }
    char manifest[4096], directory[4096];
    snprintf(manifest, sizeof manifest, "%s/documents.tsv", root);
    snprintf(directory, sizeof directory, "%s/index", root);
    FILE *f = fopen(manifest, "w");
    expect(f != 0, "manifest fixture");
    if (!f)
        return 1;
    fputs("id\tpath\turl\ttitle\tjournal\n", f);
    const char *texts[] = {"dark dark matter particles", "dark energy electron", "quark matter",
                           "electron quark ракеты has дети"};
    for (unsigned i = 0; i < 4; ++i) {
        char path[4096];
        snprintf(path, sizeof path, "%s/doc%u.txt.gz", root, i);
        gzip_text(path, texts[i]);
        fprintf(f, "%u\t%s\thttps://example.test/%u\tArticle \"%u\"\tTest journal\n", i, path, i,
                i);
    }
    fclose(f);
    char *args[] = {(char *)"build", manifest, directory, (char *)"raw", (char *)"3"};
    build_case(args, "Построение raw-индекса маленькими блоками");
    check_query(directory, "dark matter\n", "\"ids\":[0]");
    check_query(directory, "[dark || quark] !electron\n", "\"ids\":[0,2]");
    check_query(directory, "dark || quark matter\n", "\"ids\":[0,1,2]");
    check_query(directory, "!!dark\n", "\"ids\":[0,1]");
    check_query(directory, "!!!dark\n", "\"ids\":[2,3]");
    check_query(directory, "ракеты\n", "\"ids\":[3]");
    check_query(directory, "missing\n", "\"ids\":[]");
    check_query(directory, "\n", "\"ids\":[]");
    int status = 0;
    current_input = "!missing; offset=1; limit=2; raw; четыре документа";
    char *t = search_capture(directory, "!missing\n", status, "1", "2");
    report.check("Пагинация сохраняет полное число ответов", current_input,
                 "код=0; count=4; ids=[1,2]", t,
                 status == 0 && t && strstr(t, "\"count\":4") && strstr(t, "\"ids\":[1,2]"));
    report.check("Экранирование кавычек заголовка", current_input, "Article \\\"1\\\"", t,
                 t && strstr(t, "Article \\\"1\\\""));
    free(t);
    current_input = "dark & matter; (dark]; dark ||; (); затем корректный dark";
    t = search_capture(directory, "dark & matter\n(dark]\ndark ||\n()\ndark\n", status);
    report.number("Некорректный пакет запросов возвращает ошибку", current_input, 1, status);
    report.check("После ошибочных запросов выполняется корректный", current_input,
                 "есть error и ответ ids=[0,1]", t,
                 t && strstr(t, "\"error\":") && strstr(t, "\"ids\":[0,1]"));
    free(t);
    char deep[1100];
    memset(deep, '!', 600);
    memcpy(deep + 600, "dark\n", 6);
    current_input = "600 операторов ! перед dark; предел глубины 256";
    t = search_capture(directory, deep, status);
    report.check("Защита от слишком глубокого выражения", current_input,
                 "код=1; Query nesting exceeds 256", t,
                 status == 1 && t && strstr(t, "exceeds 256"));
    free(t);
    args[3] = (char *)"stem";
    build_case(args, "Перестроение каталога в режиме stem");
    check_query(directory, "particle\n", "\"ids\":[0]");
    check_query(directory, "ракета\n", "\"ids\":[3]");
    args[3] = (char *)"lemma";
    build_case(args, "Построение lemma-индекса с расширяющимися леммами");
    check_query(directory, "have\n", "\"ids\":[3]");
    check_query(directory, "ребенок\n", "\"ids\":[3]");
    f = fopen(manifest, "w");
    expect(f != 0, "normalization fixture manifest");
    if (!f)
        return 1;
    fputs("id\tpath\turl\ttitle\tjournal\n", f);
    const char *form_texts[] = {"study run red-blue", "studies running red blue", "red", "blue"};
    const char *form_titles[] = {"Overview", "Study run", "Excluded", "Red blue"};
    for (unsigned i = 0; i < 4; ++i) {
        char path[4096];
        snprintf(path, sizeof path, "%s/doc%u.txt.gz", root, i);
        gzip_text(path, form_texts[i]);
        fprintf(f, "%u\t%s\thttps://example.test/%u\t%s\tTest journal\n", i, path, i,
                form_titles[i]);
    }
    fclose(f);
    args[3] = (char *)"raw";
    build_case(args, "Контрольный индекс без морфологии");
    check_query(directory, "red-blue\n", "\"ids\":[0]");
    check_query(directory, "study || studies\n", "\"ids\":[1,0]");
    args[3] = (char *)"stem";
    build_case(args, "Индекс словоформ и дефисных слов");
    check_query(directory, "study run\n", "\"ids\":[1,0]");
    check_query(directory, "red-blue\n", "\"ids\":[0,1]");
    check_query(directory, "!study\n", "\"ids\":[2,3]");
    current_input = "study run; stem; order=id";
    t = search_capture(directory, "study run\n", status, 0, 0, "id");
    report.check("Явная сортировка по ID", current_input, "код=0; ids=[0,1]", t,
                 status == 0 && t && strstr(t, "\"ids\":[0,1]"));
    free(t);
    current_input = "study run; stem; offset=0; limit=1";
    t = search_capture(directory, "study run\n", status, "0", "1");
    report.check("Первая страница ранжированной выдачи", current_input, "код=0; count=2; ids=[1]", t,
                 status == 0 && t && strstr(t, "\"count\":2") && strstr(t, "\"ids\":[1]"));
    free(t);
    current_input = "study run; stem; offset=1; limit=1";
    t = search_capture(directory, "study run\n", status, "1", "1");
    report.check("Вторая страница ранжированной выдачи", current_input, "код=0; ids=[0]", t,
                 status == 0 && t && strstr(t, "\"ids\":[0]"));
    free(t);
    const char *names[] = {"dictionary.bin", "postings.bin", "documents.bin", "meta.bin",
                           "stats.json"};
    for (unsigned i = 0; i < 5; ++i) {
        char path[4096];
        snprintf(path, sizeof path, "%s/%s", directory, names[i]);
        remove(path);
    }
    rmdir(directory);
    remove(manifest);
    for (unsigned i = 0; i < 4; ++i) {
        char path[4096];
        snprintf(path, sizeof path, "%s/doc%u.txt.gz", root, i);
        remove(path);
    }
    rmdir(root);
    return report.finish();
}
