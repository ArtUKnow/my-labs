#include "server_parts.h"
#include "mongo_corpus.h"
#include <errno.h>

namespace web {
int article_preview(const char *parameters, Text &output) {
    if (!parameters || strncmp(parameters, "id=", 3) || !parameters[3] || parameters[3] == '-') {
        output.add("{\"error\":\"Нужен номер статьи\"}");
        return 400;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long id = strtoull(parameters + 3, &end, 10);
    if (errno || *end || id > UINT32_MAX) {
        output.add("{\"error\":\"Некорректный номер статьи\"}");
        return 400;
    }
    const char *uri = getenv("IR_CORPUS_URI");
    if (!uri || !*uri)
        uri = "mongodb://127.0.0.1:27017/mai_labs?serverSelectionTimeoutMS=5000";
    IrMongoCorpus reader(uri, 1, true, (int64_t)id);
    IrArticle article;
    if (!reader.next(article)) {
        bool good = reader.good();
        output.add(good ? "{\"error\":\"Статья не найдена\"}"
                        : "{\"error\":\"Не удалось прочитать корпус\"}");
        return good ? 404 : 500;
    }
    size_t length = 0;
    char *text = ir_article_text(article, length);
    if (!text) {
        output.add("{\"error\":\"Не удалось распаковать статью\"}");
        return 500;
    }
    output.format("{\"id\":%u,\"title\":", article.id);
    write_json_string(output, article.title);
    output.add(",\"url\":");
    write_json_string(output, article.url);
    output.add(",\"journal\":");
    write_json_string(output, article.journal);
    output.add(",\"text\":");
    write_json_string(output, text);
    output.letter('}');
    free(text);
    return 200;
}
}
