#include "examples.h"
#include "corpus.h"
#include "mongo_corpus.h"
#include "crawler.h"
#include "index.h"
#include "inspection.h"
#include "text.h"
#include <errno.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

namespace web {
namespace {
struct Example {
    const char *id;
    int lab;
    const char *title, *description, *input;
    const char *args[7];
    bool sample;
    const char *result_file;
};
const Example examples[] = {
    {"corpus-size",
     1,
     "Объём выбранных статей",
     "Посчитать размеры оригиналов, сжатых и распакованных текстов выбранной части корпуса.",
     NULL,
     {"corpus-stats", "mongodb://127.0.0.1:27017/mai_labs", "", NULL},
     true,
     ""},
    {"corpus-paths",
     1,
     "Каталог MongoDB",
     "Прочитать выбранное количество отдельных документов articles из MongoDB.",
     NULL,
     {"catalog", "mongodb://127.0.0.1:27017/mai_labs", NULL},
     true,
     NULL},
    {"crawler-test",
     2,
     "Загрузить статьи в MongoDB",
     "Настоящая загрузка оригиналов выбранных статей в MongoDB, отдельная база mai_labs_demo. "
     "Параметры показаны в команде.",
     NULL,
     {"crawl", "", NULL},
     true,
     NULL},
    {"crawler-state",
     2,
     "Данные в MongoDB",
     "Запросить актуальное количество статей, загруженных оригиналов и незавершённых заданий в "
     "MongoDB.",
     NULL,
     {"inspect", "crawler", NULL},
     false,
     NULL},
    {"tokens-words",
     3,
     "Слова, регистр, пунктуация",
     "Текст передаётся в стандартный ввод. В выводе — токены в нижнем регистре.",
     "Dark matter, частицы и Союз-2: 3.14 GeV!\n",
     {"tokenize", NULL},
     false,
     NULL},
    {"tokens-numbers",
     3,
     "Числа и разделители",
     "Проверить десятичные числа, дефис, точку и апостроф.",
     "3.14 1,25 x.y Союз-2 O’Neill 42\n",
     {"tokenize", NULL},
     false,
     NULL},
    {"tokens-unicode",
     3,
     "Разные алфавиты",
     "Кириллица, греческие буквы, китайские символы, арабские цифры.",
     "РАКЕТА ЁЖ ΑΒ 中文 ١٢٣\n",
     {"tokenize", NULL},
     false,
     NULL},
    {"tokens-tests",
     3,
     "Юнит-тесты токенизации",
     "Выполнить отдельные тесты токенизатора, включая границы токенов и Unicode.",
     NULL,
     {"test-tokenizer", NULL},
     false,
     NULL},
    {"stem-russian",
     4,
     "Русские формы слов",
     "Одна строка — одно слово. Справа показывается результат стемминга.",
     "ракеты\nспутников\nмашинами\nёлки\n",
     {"stem", NULL},
     false,
     NULL},
    {"stem-english",
     4,
     "Английские формы слов",
     "Сравнить основы слов с разными окончаниями.",
     "particles\nrunning\nclasses\nstudies\n",
     {"stem", NULL},
     false,
     NULL},
    {"lemma-words",
     4,
     "Правила лемматизации",
     "Посмотреть результат имеющихся словарных исключений и правил.",
     "went\nchildren\nдети\nhas\n",
     {"lemma", NULL},
     false,
     NULL},
    {"stem-tests",
     4,
     "Юнит-тесты стемминга",
     "Отдельные тесты русского и английского стемминга, правил лемматизации.",
     NULL,
     {"test-stemmer", NULL},
     false,
     NULL},
    {"zipf-sample",
     5,
     "Частоты выбранных статей",
     "Новый расчёт на выбранном количестве статей. JSON и SVG записываются отдельно в "
     "build/examples.",
     NULL,
     {"zipf", "mongodb://127.0.0.1:27017/mai_labs", "", "", NULL},
     true,
     ""},
    {"zipf-full",
     5,
     "Распределение полного корпуса",
     "Прочитать сохранённые частоты и параметры закона Ципфа для всего корпуса.",
     NULL,
     {"inspect", "zipf", NULL},
     false,
     NULL},
    {"index-stem",
     7,
     "Построить индекс: стемминг",
     "Реальная сборка отдельного индекса выбранных статей, блок — 5 000 000 токенов.",
     NULL,
     {"build", "mongodb://127.0.0.1:27017/mai_labs", "", "stem", "5000000", NULL},
     true,
     ""},
    {"index-raw",
     7,
     "Построить индекс: без стемминга",
     "Выбранное количество статей, исходные токены. Можно сравнить размер словаря.",
     NULL,
     {"build", "mongodb://127.0.0.1:27017/mai_labs", "", "raw", "5000000", NULL},
     true,
     ""},
    {"index-size",
     7,
     "Размер файлов полного индекса",
     "Измерить dictionary.bin, postings.bin, documents.bin, meta.bin и архив.",
     NULL,
     {"inspect", "index", NULL},
     false,
     NULL},
    {"index-counts",
     7,
     "Термины и постинги",
     "Параметры сохранённой полной сборки индекса.",
     NULL,
     {"inspect", "terms", NULL},
     false,
     NULL},
    {"search-and",
     8,
     "И: тёмная материя",
     "Пробел между словами означает И. Поиск по полному индексу, первые пять статей.",
     "dark matter\n",
     {"search", "lab01_corpus/data/native_index", "--limit", "5", NULL},
     false,
     NULL},
    {"search-or",
     8,
     "ИЛИ и скобки",
     "Статьи с neutrino или quark, одновременно содержащие mass.",
     "(neutrino || quark) mass\n",
     {"search", "lab01_corpus/data/native_index", "--limit", "5", NULL},
     false,
     NULL},
    {"search-not",
     8,
     "Исключение слова",
     "Статьи с higgs без boson.",
     "higgs !boson\n",
     {"search", "lab01_corpus/data/native_index", "--limit", "5", NULL},
     false,
     NULL},
    {"search-nested",
     8,
     "Вложенное выражение",
     "Сочетание скобок, ИЛИ и отрицания по полному корпусу.",
     "((dark matter) || (higgs boson)) !supersymmetry\n",
     {"search", "lab01_corpus/data/native_index", "--limit", "5", NULL},
     false,
     NULL}};
void quote(Text &out, const char *text) {
    out.letter('"');
    for (; *text; ++text) {
        unsigned char c = (unsigned char)*text;
        if (c == '"' || c == '\\') {
            out.letter('\\');
            out.letter(c);
        } else if (c < 32)
            out.format("\\u%04x", c);
        else
            out.letter(c);
    }
    out.letter('"');
}
bool parameter(const char *parameters, const char *name, Text &value) {
    if (!parameters)
        return false;
    for (const char *part = parameters; *part;) {
        const char *end = strchr(part, '&');
        if (!end)
            end = part + strlen(part);
        const char *equal = (const char *)memchr(part, '=', end - part);
        if (equal && (size_t)(equal - part) == strlen(name) && !strncmp(part, name, equal - part))
            return decode_url(equal + 1, end - equal - 1, value);
        part = *end ? end + 1 : end;
    }
    return false;
}
const Example *find_example(const char *id) {
    for (const Example &example : examples)
        if (!strcmp(example.id, id))
            return &example;
    return NULL;
}
void shell_quote(Text &out, const char *text) {
    out.letter('\'');
    for (; *text; ++text) {
        if (*text == '\'')
            out.add("'\\''");
        else
            out.letter(*text);
    }
    out.letter('\'');
}
const char *corpus_uri = "mongodb://127.0.0.1:27017/mai_labs";
unsigned available_documents() {
    return (unsigned)ir_mongo_count(corpus_uri);
}
bool document_count(const char *parameters, unsigned maximum, unsigned &count) {
    count = maximum < 100 ? maximum : 100;
    Text value;
    if (!parameter(parameters, "documents", value))
        return maximum > 0;
    if (!value.size)
        return false;
    for (const char *p = value.data; *p; ++p)
        if (*p < '0' || *p > '9')
            return false;
    errno = 0;
    char *end = NULL;
    unsigned long parsed = strtoul(value.data, &end, 10);
    if (errno || *end || parsed < 1 || parsed > maximum)
        return false;
    count = (unsigned)parsed;
    return true;
}
struct SelectedExample {
    Example value;
    Text paths[4];
    unsigned documents;
    SelectedExample(const Example &base, unsigned count) : value(base), documents(count) {
        if (!base.sample)
            return;
        const char *name = base.args[0];
        paths[3].format("%u", count);
        if (!strcmp(name, "crawl")) {
            paths[0].format("build/examples/crawler_%u.yaml", count);
            value.args[1] = paths[0].data;
            value.args[2] = NULL;
        } else if (!strcmp(name, "catalog")) {
            value.args[2] = paths[3].data;
            value.args[3] = NULL;
        } else if (!strcmp(name, "corpus-stats")) {
            paths[0].format("build/examples/corpus_%u.json", count);
            value.args[2] = paths[0].data;
            value.args[3] = paths[3].data;
            value.args[4] = NULL;
            value.result_file = paths[0].data;
        } else if (!strcmp(name, "zipf")) {
            paths[0].format("build/examples/zipf_%u.json", count);
            paths[1].format("build/examples/zipf_%u.svg", count);
            value.args[2] = paths[0].data;
            value.args[3] = paths[1].data;
            value.args[4] = paths[3].data;
            value.args[5] = NULL;
            value.result_file = paths[0].data;
        } else if (!strcmp(name, "build")) {
            paths[0].format("build/examples/index_%s_%u", base.args[3], count);
            paths[1].format("%s/stats.json", paths[0].data);
            value.args[2] = paths[0].data;
            value.args[5] = paths[3].data;
            value.args[6] = NULL;
            value.result_file = paths[1].data;
        }
    }
};
void crawler_config(unsigned documents, Text &out) {
    out.format("db:\n  uri: mongodb://127.0.0.1:27017/?serverSelectionTimeoutMS=5000\n  name: "
               "mai_labs_demo\nlogic:\n  workers: 4\n  delay: 0.05\n  timeout: 15\n  max_pages: "
               "%u\n  recrawl_after: 0\n  retry_delay: 60\ncorpus:\n  mongodb: "
               "mongodb://127.0.0.1:27017/mai_labs\n  documents: %u\n  include_landing: false\n",
               documents, documents);
}
void command(const Example &example, Text &out, unsigned documents) {
    if (!strcmp(example.args[0], "inspect")) {
        inspection_command(example.args[1], out);
        return;
    }
    if (example.sample)
        out.add("mkdir -p build/examples\n");
    if (!strcmp(example.args[0], "crawl")) {
        out.format("cat > %s <<'YAML'\n", example.args[1]);
        crawler_config(documents, out);
        out.add("YAML\n");
    }
    if (example.input) {
        out.add("printf '%s' ");
        shell_quote(out, example.input);
        out.add(" | ");
    }
    out.add("./build/ir");
    for (int i = 0; example.args[i]; ++i) {
        out.letter(' ');
        out.add(example.args[i]);
    }
    if (example.result_file) {
        out.add("\ncat ");
        out.add(example.result_file);
    }
}
bool make_directory(const char *path) {
    if (!mkdir(path, 0755))
        return true;
    struct stat info;
    return errno == EEXIST && !stat(path, &info) && S_ISDIR(info.st_mode);
}
bool prepare_example(const Example &example, unsigned documents) {
    if (strcmp(example.args[0], "crawl"))
        return true;
    Text content;
    crawler_config(documents, content);
    FILE *file = fopen(example.args[1], "w");
    if (!file)
        return false;
    bool good = fwrite(content.data, 1, content.size, file) == content.size;
    if (fclose(file))
        good = false;
    return good;
}
int dispatch(const Example &example) {
    char *args[7];
    int count = 0;
    while (example.args[count]) {
        args[count] = (char *)example.args[count];
        ++count;
    }
    args[count] = NULL;
    const char *name = args[0];
    if (!strcmp(name, "inspect"))
        return ir_inspection_main(count, args);
    if (!strcmp(name, "prepare"))
        return ir_prepare_main(count, args);
    if (!strcmp(name, "corpus-stats"))
        return ir_mongo_stats_main(count, args);
    if (!strcmp(name, "catalog"))
        return ir_mongo_catalog_main(count, args);
    if (!strcmp(name, "crawl"))
        return ir_crawler_main(count, args);
    if (!strcmp(name, "test-crawler"))
        return ir_crawler_tests();
    if (!strcmp(name, "test-tokenizer"))
        return ir_tokenizer_tests();
    if (!strcmp(name, "test-stemmer"))
        return ir_stemmer_tests();
    if (!strcmp(name, "tokenize"))
        return ir_tokenizer_main(count, args);
    if (!strcmp(name, "stem") || !strcmp(name, "lemma"))
        return ir_stem_main(count, args);
    if (!strcmp(name, "zipf"))
        return ir_zipf_main(count, args);
    if (!strcmp(name, "build"))
        return ir_index_main(count, args);
    if (!strcmp(name, "search"))
        return ir_search_main(count, args);
    fprintf(stderr, "Unknown example command\n");
    return 2;
}
int execute(const Example &example, unsigned documents, Text &body) {
    FILE *input = tmpfile(), *output = tmpfile();
    if (!input || !output) {
        if (input)
            fclose(input);
        if (output)
            fclose(output);
        body.add("{\"ok\":false,\"output\":\"Не удалось создать файл вывода\"}");
        return 500;
    }
    if (example.input)
        fwrite(example.input, 1, strlen(example.input), input);
    rewind(input);
    fflush(NULL);
    timespec start, finish;
    clock_gettime(CLOCK_MONOTONIC, &start);
    pid_t child = fork();
    if (child < 0) {
        fclose(input);
        fclose(output);
        body.add("{\"ok\":false,\"output\":\"Не удалось создать процесс\"}");
        return 500;
    }
    if (!child) {
        alarm(example.sample ? 600 : 30);
        dup2(fileno(input), STDIN_FILENO);
        dup2(fileno(output), STDOUT_FILENO);
        dup2(fileno(output), STDERR_FILENO);
        clearerr(stdin);
        clearerr(stdout);
        clearerr(stderr);
        bool ready = make_directory("build") && make_directory("build/examples") &&
                     (!example.sample || prepare_example(example, documents));
        int result = 1;
        if (!ready)
            fprintf(stderr, "Cannot prepare example files\n");
        else
            result = dispatch(example);
        if (!result && example.result_file) {
            FILE *file = fopen(example.result_file, "r");
            if (!file) {
                perror(example.result_file);
                result = 1;
            } else {
                char buffer[4096];
                size_t n;
                while ((n = fread(buffer, 1, sizeof buffer, file)))
                    fwrite(buffer, 1, n, stdout);
                if (ferror(file))
                    result = 1;
                fclose(file);
            }
        }
        fflush(stdout);
        fflush(stderr);
        _exit(result);
    }
    fclose(input);
    int result = 0;
    rusage usage = {};
    pid_t waited;
    do {
        waited = wait4(child, &result, 0, &usage);
    } while (waited < 0 && errno == EINTR);
    clock_gettime(CLOCK_MONOTONIC, &finish);
    rewind(output);
    Text text;
    char buffer[4096];
    size_t n;
    while (text.size < 256 * 1024 && (n = fread(buffer, 1, sizeof buffer, output)))
        text.add(buffer, n);
    fclose(output);
    bool ok = waited == child && WIFEXITED(result) && WEXITSTATUS(result) == 0;
    if (!ok && !text.size)
        text.add("Процесс завершился с ошибкой или превысил лимит времени.\n");
    uint64_t peak = usage.ru_maxrss;
#ifndef __APPLE__
    peak *= 1024;
#endif
    double elapsed =
        (finish.tv_sec - start.tv_sec) * 1000. + (finish.tv_nsec - start.tv_nsec) / 1000000.;
    Text shown;
    command(example, shown, documents);
    body.format("{\"ok\":%s,\"elapsed_ms\":%.3f,\"peak_rss_bytes\":%llu,\"command\":",
                ok ? "true" : "false", elapsed, (unsigned long long)peak);
    quote(body, shown.data);
    body.add(",\"output\":");
    quote(body, text.data);
    body.add("}");
    return ok ? 200 : 500;
}
}
bool examples_route(const char *path, const char *parameters, Text &body, const char *&type,
                    int &status) {
    if (strcmp(path, "/api/examples") && strcmp(path, "/api/execute"))
        return false;
    type = "application/json; charset=utf-8";
    Text id;
    const Example *base = NULL;
    if (!strcmp(path, "/api/execute")) {
        base = parameter(parameters, "example", id) ? find_example(id.data) : NULL;
        if (!base) {
            status = 400;
            body.add("{\"ok\":false,\"output\":\"Неизвестный пример\"}");
            return true;
        }
    }
    unsigned maximum = available_documents(), documents = 0;
    if (!maximum) {
        status = 500;
        body.add("{\"ok\":false,\"output\":\"Не удалось прочитать каталог документов\"}");
        return true;
    }
    if (!document_count(parameters, maximum, documents)) {
        status = 400;
        body.format("{\"ok\":false,\"output\":\"Введите целое число документов от 1 до %u\"}",
                    maximum);
        return true;
    }
    if (base) {
        SelectedExample selected(*base, documents);
        status = execute(selected.value, documents, body);
        return true;
    }
    Text lab;
    int number = 0;
    if (parameter(parameters, "lab", lab)) {
        char *end = NULL;
        long parsed = strtol(lab.data, &end, 10);
        if (*lab.data && !*end && parsed >= 1 && parsed <= 8)
            number = (int)parsed;
    }
    body.letter('[');
    bool first = true;
    for (const Example &base_example : examples)
        if (base_example.lab == number) {
            SelectedExample selected(base_example, documents);
            const Example &example = selected.value;
            if (!first)
                body.letter(',');
            first = false;
            Text shown;
            command(example, shown, documents);
            body.add("{\"id\":");
            quote(body, example.id);
            body.add(",\"title\":");
            quote(body, example.title);
            body.add(",\"description\":");
            quote(body, example.description);
            body.add(",\"command\":");
            quote(body, shown.data);
            body.format(",\"sample\":%s,\"documents\":%u,\"max_documents\":%u}",
                        example.sample ? "true" : "false", documents, maximum);
        }
    body.letter(']');
    if (first)
        status = 400;
    return true;
}
int examples_tests() {
    int errors = 0;
    if (find_example("rm -rf /"))
        ++errors;
    for (size_t i = 0; i < sizeof examples / sizeof *examples; ++i) {
        const Example &example = examples[i];
        if (example.lab == 6)
            ++errors;
        for (size_t j = 0; j < i; ++j)
            if (!strcmp(example.id, examples[j].id))
                ++errors;
    }
    unsigned count = 0;
    if (!document_count("documents=37", 100, count) || count != 37)
        ++errors;
    const char *bad_counts[] = {"documents=0",
                                "documents=-1",
                                "documents=1.5",
                                "documents=101",
                                "documents=",
                                "documents=2%3Becho",
                                "documents=999999999999999999999999"};
    for (const char *bad : bad_counts)
        if (document_count(bad, 100, count))
            ++errors;
    SelectedExample selected(*find_example("index-stem"), 37);
    Text shown;
    command(selected.value, shown, 37);
    if (!strstr(shown.data, "mongodb://") || !strstr(shown.data, "5000000 37") ||
        !strstr(shown.data, "index_stem_37"))
        ++errors;
    Text quoted;
    shell_quote(quoted, "a'b");
    if (strcmp(quoted.data, "'a'\\''b'"))
        ++errors;
    Text body;
    const char *type = "";
    int status = 200;
    if (!examples_route("/api/execute", "example=unknown", body, type, status) || status != 400)
        ++errors;
    fprintf(stderr, "example helpers: %s (%d failures)\n", errors ? "FAILED" : "OK", errors);
    return errors;
}
}
