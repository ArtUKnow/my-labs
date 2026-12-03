#include "mongo_corpus.h"
#include <mongoc/mongoc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
namespace {
struct State {
    mongoc_client_t *client = NULL;
    mongoc_collection_t *collection = NULL;
    mongoc_cursor_t *cursor = NULL;
    bool ok = false, content = true;
    ~State() {
        if (cursor)
            mongoc_cursor_destroy(cursor);
        if (collection)
            mongoc_collection_destroy(collection);
        if (client)
            mongoc_client_destroy(client);
    }
};
const char *text(const bson_t *doc, const char *key) {
    bson_iter_t it;
    return bson_iter_init_find(&it, doc, key) && BSON_ITER_HOLDS_UTF8(&it)
               ? bson_iter_utf8(&it, NULL)
               : "";
}
int64_t number(const bson_t *doc, const char *key) {
    bson_iter_t it;
    return bson_iter_init_find(&it, doc, key) ? bson_iter_as_int64(&it) : 0;
}
void quoted(FILE *out, const char *s) {
    fputc('"', out);
    for (; *s; ++s) {
        unsigned char c = *s;
        if (c == '"' || c == '\\') {
            fputc('\\', out);
            fputc(c, out);
        } else if (c < 32)
            fprintf(out, "\\u%04x", c);
        else
            fputc(c, out);
    }
    fputc('"', out);
}
}
bool ir_mongo_uri(const char *source) {
    return !strncmp(source, "mongodb://", 10) || !strncmp(source, "mongodb+srv://", 14);
}
IrMongoCorpus::IrMongoCorpus(const char *uri, uint64_t limit, bool content, int64_t article_id)
    : state(new State) {
    mongoc_init();
    State &s = *(State *)state;
    s.content = content;
    bson_error_t error = {};
    mongoc_uri_t *parsed = mongoc_uri_new_with_error(uri, &error);
    if (!parsed) {
        fprintf(stderr, "MongoDB URI: %s\n", error.message);
        return;
    }
    const char *db = mongoc_uri_get_database(parsed);
    if (!db || !*db) {
        fprintf(stderr, "MongoDB URI must specify a database\n");
        mongoc_uri_destroy(parsed);
        return;
    }
    s.client = mongoc_client_new_from_uri(parsed);
    s.collection = mongoc_client_get_collection(s.client, db, "articles");
    mongoc_uri_destroy(parsed);
    bson_t query = BSON_INITIALIZER, options = BSON_INITIALIZER, sort = BSON_INITIALIZER;
    if (article_id >= 0)
        BSON_APPEND_INT64(&query, "_id", article_id);
    BSON_APPEND_INT32(&sort, "_id", 1);
    BSON_APPEND_DOCUMENT(&options, "sort", &sort);
    BSON_APPEND_INT32(&options, "batchSize", 32);
    if (limit)
        BSON_APPEND_INT64(&options, "limit", limit);
    bson_t projection = BSON_INITIALIZER;
    if (!content) {
        BSON_APPEND_INT32(&projection, "text_gzip", 0);
        BSON_APPEND_DOCUMENT(&options, "projection", &projection);
    }
    s.cursor = mongoc_collection_find_with_opts(s.collection, &query, &options, NULL);
    bson_destroy(&projection);
    s.ok = true;
    bson_destroy(&query);
    bson_destroy(&options);
    bson_destroy(&sort);
}
IrMongoCorpus::~IrMongoCorpus() {
    delete (State *)state;
}
bool IrMongoCorpus::good() const {
    return ((State *)state)->ok;
}
bool IrMongoCorpus::next(IrArticle &article) {
    State &s = *(State *)state;
    if (!s.ok)
        return false;
    const bson_t *doc = NULL;
    if (!mongoc_cursor_next(s.cursor, &doc)) {
        bson_error_t error = {};
        if (mongoc_cursor_error(s.cursor, &error)) {
            fprintf(stderr, "MongoDB corpus: %s\n", error.message);
            s.ok = false;
        }
        return false;
    }
    bson_iter_t it;
    bool has_content = bson_iter_init_find(&it, doc, "text_gzip") && BSON_ITER_HOLDS_BINARY(&it);
    if (s.content && !has_content) {
        fprintf(stderr, "Article has no text_gzip\n");
        s.ok = false;
        return false;
    }
    uint32_t n = 0;
    bson_subtype_t subtype;
    const uint8_t *data = NULL;
    if (has_content)
        bson_iter_binary(&it, &subtype, &n, &data);
    int64_t id = number(doc, "_id");
    if (id < 0 || id > UINT32_MAX) {
        s.ok = false;
        return false;
    }
    article.doi = text(doc, "doi");
    article.year = atoi(text(doc, "year"));
    article.id = id;
    article.url = text(doc, "url");
    article.title = text(doc, "title");
    article.journal = text(doc, "journal");
    article.record_id = text(doc, "record_id");
    article.xml_url = text(doc, "xml_url");
    article.pdf_url = text(doc, "pdf_url");
    article.source_format = text(doc, "source_format");
    article.gzip = data;
    article.gzip_size = n;
    article.source_bytes = number(doc, "source_bytes");
    article.source_words = number(doc, "source_words");
    return true;
}
char *ir_article_text(const IrArticle &article, size_t &length) {
    z_stream stream = {};
    if (inflateInit2(&stream, 31) != Z_OK)
        return NULL;
    stream.next_in = (Bytef *)article.gzip;
    stream.avail_in = article.gzip_size;
    size_t cap = 65536;
    length = 0;
    char *data = (char *)malloc(cap);
    int status = Z_OK;
    while (data && status == Z_OK) {
        if (cap - length < 65536) {
            cap *= 2;
            char *next = (char *)realloc(data, cap);
            if (!next) {
                free(data);
                data = NULL;
                break;
            }
            data = next;
        }
        stream.next_out = (Bytef *)data + length;
        stream.avail_out = cap - length - 1;
        uInt available = stream.avail_out;
        status = inflate(&stream, Z_NO_FLUSH);
        length += available - stream.avail_out;
    }
    inflateEnd(&stream);
    if (!data || status != Z_STREAM_END) {
        free(data);
        fprintf(stderr, "Invalid article gzip\n");
        return NULL;
    }
    data[length] = 0;
    return data;
}
uint64_t ir_mongo_count(const char *uri) {
    IrMongoCorpus corpus(uri);
    State &s = *(State *)corpus.state;
    if (!s.ok)
        return 0;
    bson_t q = BSON_INITIALIZER;
    bson_error_t error = {};
    int64_t n = mongoc_collection_count_documents(s.collection, &q, NULL, NULL, NULL, &error);
    bson_destroy(&q);
    if (n < 0) {
        fprintf(stderr, "MongoDB corpus: %s\n", error.message);
        return 0;
    }
    return n;
}
int ir_mongo_stats_main(int argc, char **argv) {
    if (argc < 3 || argc > 4) {
        fprintf(stderr, "usage: corpus-stats MONGODB_URI OUTPUT_JSON [DOCUMENTS]\n");
        return 2;
    }
    IrMongoCorpus corpus(argv[1], argc == 4 ? strtoull(argv[3], NULL, 10) : 0);
    IrArticle article;
    uint64_t docs = 0, bytes = 0, stored = 0, raw = 0, words = 0, minimum = UINT64_MAX,
             metadata_words = 0;
    while (corpus.next(article)) {
        size_t n = 0;
        char *body = ir_article_text(article, n);
        if (!body)
            return 1;
        bool inside = false;
        uint64_t count = 0;
        for (size_t i = 0; i < n; ++i) {
            unsigned char c = body[i];
            bool gap = c == 32 || (c >= 9 && c <= 13);
            if (!gap && !inside)
                ++count;
            inside = !gap;
        }
        free(body);
        docs++;
        bytes += n;
        stored += article.gzip_size;
        raw += article.source_bytes;
        metadata_words += article.source_words;
        words += count;
        if (count < minimum)
            minimum = count;
    }
    if (!corpus.good() || !docs)
        return 1;
    FILE *out = fopen(argv[2], "w");
    if (!out)
        return 1;
    fprintf(out,
            "{\"storage\":\"MongoDB "
            "articles\",\"documents\":%llu,\"raw_bytes\":%llu,\"text_bytes\":%llu,\"stored_bytes\":"
            "%llu,\"words\":%llu,\"minimum_text_words_ascii_whitespace\":%llu,\"avg_raw_bytes\":%."
            "6f,\"avg_text_bytes\":%.6f,\"avg_words\":%.6f,\"source_metadata_words\":%llu}\n",
            (unsigned long long)docs, (unsigned long long)raw, (unsigned long long)bytes,
            (unsigned long long)stored, (unsigned long long)words, (unsigned long long)minimum,
            (double)raw / docs, (double)bytes / docs, (double)words / docs,
            (unsigned long long)metadata_words);
    return fclose(out) ? 1 : 0;
}
int ir_mongo_catalog_main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "usage: catalog MONGODB_URI [DOCUMENTS]\n");
        return 2;
    }
    IrMongoCorpus corpus(argv[1], argc == 3 ? strtoull(argv[2], NULL, 10) : 0, false);
    IrArticle a;
    unsigned count = 0;
    puts("{\"storage\":\"MongoDB articles\",\"examples\":[");
    while (corpus.next(a)) {
        if (count < 3) {
            if (count)
                puts(",");
            printf("{\"id\":%u,\"title\":", a.id);
            quoted(stdout, a.title);
            fputs(",\"url\":", stdout);
            quoted(stdout, a.url);
            fputs(",\"journal\":", stdout);
            quoted(stdout, a.journal);
            putchar('}');
        }
        ++count;
    }
    printf("],\"documents\":%u}\n", count);
    return corpus.good() && count ? 0 : 1;
}
