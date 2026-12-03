#ifndef IR_CRAWLER_DATABASE_H
#define IR_CRAWLER_DATABASE_H
#include "crawler_http.h"
struct Database {
    int lock = -1;
    mongoc_client_t *client = NULL;
    mongoc_collection_t *documents = NULL, *queue = NULL;
    ~Database() {
        if (lock >= 0) {
            flock(lock, LOCK_UN);
            close(lock);
        }
        if (documents)
            mongoc_collection_destroy(documents);
        if (queue)
            mongoc_collection_destroy(queue);
        if (client)
            mongoc_client_destroy(client);
    }
};
bool database_error(bool good, const bson_error_t &error) {
    if (!good)
        fprintf(stderr, "MongoDB: %s\n", error.message);
    return good;
}
int64_t integer(const bson_t *doc, const char *key) {
    bson_iter_t it;
    return bson_iter_init_find(&it, doc, key) ? bson_iter_as_int64(&it) : 0;
}
const char *string_value(const bson_t *doc, const char *key) {
    bson_iter_t it;
    return bson_iter_init_find(&it, doc, key) && BSON_ITER_HOLDS_UTF8(&it)
               ? bson_iter_utf8(&it, NULL)
               : "";
}
bool update(mongoc_collection_t *collection, bson_t *filter, bson_t *values, bool upsert = false) {
    bson_t change = BSON_INITIALIZER, opts = BSON_INITIALIZER;
    BSON_APPEND_DOCUMENT(&change, "$set", values);
    BSON_APPEND_BOOL(&opts, "upsert", upsert);
    bson_error_t error = {};
    bool good = mongoc_collection_update_one(collection, filter, &change, &opts, NULL, &error);
    bson_destroy(&change);
    bson_destroy(&opts);
    return database_error(good, error);
}
bool connect_database(const Config &config, Database &db) {
    db.client = mongoc_client_new(config.uri);
    if (!db.client)
        return false;
    bson_t ping = BSON_INITIALIZER;
    BSON_APPEND_INT32(&ping, "ping", 1);
    bson_error_t error = {};
    bool good = mongoc_client_command_simple(db.client, "admin", &ping, NULL, NULL, &error);
    bson_destroy(&ping);
    if (!database_error(good, error))
        return false;
    db.documents = mongoc_client_get_collection(db.client, config.database, "raw_documents");
    db.queue = mongoc_client_get_collection(db.client, config.database, "raw_queue");
    return true;
}
bool open_database(const Config &config, Database &db) {
    for (const char *p = config.database; *p; ++p)
        if (!isalnum((unsigned char)*p) && *p != '_') {
            fprintf(stderr, "Invalid database name\n");
            return false;
        }
    char path[512];
    snprintf(path, sizeof path, "/tmp/mai-crawler-%s.lock", config.database);
    db.lock = open(path, O_RDWR | O_CREAT, 0600);
    if (db.lock < 0 || flock(db.lock, LOCK_EX | LOCK_NB)) {
        fprintf(stderr, "Crawler database already in use\n");
        return false;
    }
    if (!connect_database(config, db))
        return false;
    bson_error_t error = {};
    bool good = true;
    const char *index_json =
        "{\"createIndexes\":\"raw_queue\",\"indexes\":[{\"key\":{\"batch\":1,\"state\":1,\"next_"
        "attempt\":1,\"planned_at\":1,\"_id\":1},\"name\":\"ready_by_batch\"}]}";
    bson_t *index = bson_new_from_json((const uint8_t *)index_json, -1, &error);
    if (!index)
        return database_error(false, error);
    good = mongoc_client_command_simple(db.client, config.database, index, NULL, NULL, &error);
    bson_destroy(index);
    if (!database_error(good, error))
        return false;
    bson_t query = BSON_INITIALIZER;
    BSON_APPEND_UTF8(&query, "state", "inflight");
    bson_t set = BSON_INITIALIZER, change = BSON_INITIALIZER;
    BSON_APPEND_UTF8(&set, "state", "pending");
    BSON_APPEND_DOCUMENT(&change, "$set", &set);
    good = mongoc_collection_update_many(db.queue, &query, &change, NULL, NULL, &error);
    bson_destroy(&query);
    bson_destroy(&set);
    bson_destroy(&change);
    return database_error(good, error);
}
bool plan_queue(Database &db, const Sources &sources, const Config &config) {
    for (size_t i = 0; i < sources.size; ++i) {
        const char *url = sources.items[i]->url;
        bson_t query = BSON_INITIALIZER;
        BSON_APPEND_UTF8(&query, "_id", url);
        mongoc_cursor_t *cursor =
            mongoc_collection_find_with_opts(db.documents, &query, NULL, NULL);
        const bson_t *document = NULL;
        bool recent = mongoc_cursor_next(cursor, &document) &&
                      integer(document, "checked_at") > time(NULL) - config.recrawl_after;
        bson_error_t error = {};
        bool good = !mongoc_cursor_error(cursor, &error);
        mongoc_cursor_destroy(cursor);
        if (!database_error(good, error)) {
            bson_destroy(&query);
            return false;
        }
        if (!recent) {
            bson_t set = BSON_INITIALIZER;
            BSON_APPEND_UTF8(&set, "batch", config.batch);
            BSON_APPEND_UTF8(&set, "url", url);
            BSON_APPEND_UTF8(&set, "state", "pending");
            BSON_APPEND_INT64(&set, "planned_at", time(NULL));
            BSON_APPEND_INT64(&set, "next_attempt", 0);
            good = update(db.queue, &query, &set, true);
            bson_destroy(&set);
        }
        bson_destroy(&query);
        if (!good)
            return false;
    }
    return true;
}
bool previous_document(Database &db, const char *url, Previous &previous) {
    bson_t query = BSON_INITIALIZER;
    BSON_APPEND_UTF8(&query, "_id", url);
    mongoc_cursor_t *cursor = mongoc_collection_find_with_opts(db.documents, &query, NULL, NULL);
    const bson_t *doc = NULL;
    if (mongoc_cursor_next(cursor, &doc)) {
        previous.exists = true;
        previous.hash = copy_text(string_value(doc, "sha256"));
        previous.etag = copy_text(string_value(doc, "etag"));
        previous.modified = copy_text(string_value(doc, "last_modified"));
    }
    bson_error_t error = {};
    bool good = !mongoc_cursor_error(cursor, &error);
    mongoc_cursor_destroy(cursor);
    bson_destroy(&query);
    return database_error(good, error);
}
bool save_response(Database &db, const Source &source, const Previous &previous,
                   const Response &response, const Config &, const char *&result) {
    bool unchanged = response.status == 304;
    char hash[65] = "";
    if (unchanged && !previous.exists)
        return false;
    if (!unchanged) {
        sha256(response.body.data, response.body.size, hash);
        unchanged = previous.exists && !strcmp(hash, previous.hash);
    }
    bson_t query = BSON_INITIALIZER, set = BSON_INITIALIZER;
    BSON_APPEND_UTF8(&query, "_id", source.url);
    BSON_APPEND_INT64(&set, "checked_at", time(NULL));
    bool good = true;
    if (!unchanged) {
        Text compressed;
        good = gzip_body(response.body, compressed);
        if (good && compressed.size > 15 * 1024 * 1024) {
            fprintf(stderr,
                    "MongoDB: compressed body exceeds supported 15 MiB; document was not stored\n");
            good = false;
        }
        if (good) {
            BSON_APPEND_UTF8(&set, "url", source.url);
            BSON_APPEND_UTF8(&set, "record_id", source.record_id);
            BSON_APPEND_UTF8(&set, "record_url", source.record_url);
            BSON_APPEND_UTF8(&set, "source", source.journal);
            BSON_APPEND_UTF8(&set, "source_format", source.format);
            BSON_APPEND_UTF8(&set, "content_type",
                             response.type ? response.type : "application/octet-stream");
            BSON_APPEND_BINARY(&set, "raw_gzip", BSON_SUBTYPE_BINARY, (uint8_t *)compressed.data,
                               compressed.size);
            BSON_APPEND_INT64(&set, "raw_bytes", response.body.size);
            BSON_APPEND_UTF8(&set, "sha256", hash);
            BSON_APPEND_UTF8(&set, "etag", response.etag ? response.etag : "");
            BSON_APPEND_UTF8(&set, "last_modified", response.modified ? response.modified : "");
            BSON_APPEND_INT64(&set, "crawled_at", time(NULL));
        }
    }
    if (good)
        good = update(db.documents, &query, &set, !unchanged);
    bson_destroy(&set);
    if (good) {
        bson_t state = BSON_INITIALIZER;
        BSON_APPEND_UTF8(&state, "state", "done");
        BSON_APPEND_UTF8(&state, "last_error", "");
        good = update(db.queue, &query, &state);
        bson_destroy(&state);
    }
    bson_destroy(&query);
    result = unchanged ? "unchanged" : previous.exists ? "updated" : "downloaded";
    return good;
}
bool queue_error(Database &db, const char *url, const char *error, long delay) {
    bson_t query = BSON_INITIALIZER, set = BSON_INITIALIZER;
    BSON_APPEND_UTF8(&query, "_id", url);
    BSON_APPEND_UTF8(&set, "state", "pending");
    BSON_APPEND_UTF8(&set, "last_error", error);
    BSON_APPEND_INT64(&set, "next_attempt", time(NULL) + delay);
    bool good = update(db.queue, &query, &set);
    bson_destroy(&query);
    bson_destroy(&set);
    return good;
}
#endif
