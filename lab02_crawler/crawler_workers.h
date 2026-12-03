#ifndef IR_CRAWLER_WORKERS_H
#define IR_CRAWLER_WORKERS_H
struct Workers {
    const Sources &sources;
    const Config &config;
    pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    long claimed = 0, processed = 0, errors = 0, active = 0, peak = 0;
    bool failed = false;
    double next_start = 0;
    Workers(const Sources &s, const Config &c) : sources(s), config(c) {
    }
    ~Workers() {
        pthread_mutex_destroy(&mutex);
    }
};
struct CrawlerWorker {
    Workers *pool;
    int number;
};
void print_article_title(const Source &source) {
    const char *title = source.title && *source.title ? source.title : source.record_id;
    size_t bytes = 0, characters = 0;
    while (title[bytes] && characters < 60) {
        ++bytes;
        while (title[bytes] && ((unsigned char)title[bytes] & 0xc0) == 0x80)
            ++bytes;
        ++characters;
    }
    printf("[%s] ", source.format);
    for (size_t i = 0; i < bytes; ++i)
        putchar((unsigned char)title[i] < 32 ? ' ' : title[i]);
    if (title[bytes])
        fputs("…", stdout);
}
double clock_seconds() {
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}
char *claim_document(Workers &pool, Database &database) {
    pthread_mutex_lock(&pool.mutex);
    if (stop_requested || pool.failed ||
        (pool.config.max_pages && pool.claimed >= pool.config.max_pages)) {
        pthread_mutex_unlock(&pool.mutex);
        return NULL;
    }
    bson_t query = BSON_INITIALIZER, deadline = BSON_INITIALIZER, opts = BSON_INITIALIZER,
           sort = BSON_INITIALIZER;
    BSON_APPEND_UTF8(&query, "batch", pool.config.batch);
    BSON_APPEND_UTF8(&query, "state", "pending");
    BSON_APPEND_INT64(&deadline, "$lte", time(NULL));
    BSON_APPEND_DOCUMENT(&query, "next_attempt", &deadline);
    BSON_APPEND_INT32(&sort, "planned_at", 1);
    BSON_APPEND_INT32(&sort, "_id", 1);
    BSON_APPEND_DOCUMENT(&opts, "sort", &sort);
    BSON_APPEND_INT64(&opts, "limit", 1);
    mongoc_cursor_t *cursor = mongoc_collection_find_with_opts(database.queue, &query, &opts, NULL);
    const bson_t *doc = NULL;
    char *url = mongoc_cursor_next(cursor, &doc) ? copy_text(string_value(doc, "_id")) : NULL;
    bson_error_t error = {};
    bool good = !mongoc_cursor_error(cursor, &error);
    mongoc_cursor_destroy(cursor);
    bson_destroy(&query);
    bson_destroy(&deadline);
    bson_destroy(&opts);
    bson_destroy(&sort);
    if (good && url) {
        bson_t filter = BSON_INITIALIZER, state = BSON_INITIALIZER;
        BSON_APPEND_UTF8(&filter, "_id", url);
        BSON_APPEND_UTF8(&state, "state", "inflight");
        good = update(database.queue, &filter, &state);
        bson_destroy(&filter);
        bson_destroy(&state);
    }
    if (!good) {
        database_error(false, error);
        pool.failed = true;
        free(url);
        url = NULL;
    }
    if (url)
        ++pool.claimed;
    pthread_mutex_unlock(&pool.mutex);
    return url;
}
bool request_slot(Workers &pool) {
    while (!stop_requested) {
        pthread_mutex_lock(&pool.mutex);
        double now = clock_seconds(), wait = pool.next_start - now;
        if (wait <= 0) {
            pool.next_start = now + pool.config.delay;
            pthread_mutex_unlock(&pool.mutex);
            return true;
        }
        pthread_mutex_unlock(&pool.mutex);
        if (wait > 0.1)
            wait = 0.1;
        timespec pause = {0, (long)(wait * 1e9)};
        nanosleep(&pause, NULL);
    }
    return false;
}
void *download_worker(void *state) {
    CrawlerWorker &worker = *(CrawlerWorker *)state;
    Workers &pool = *worker.pool;
    Database database;
    if (!connect_database(pool.config, database)) {
        pthread_mutex_lock(&pool.mutex);
        pool.failed = true;
        pthread_mutex_unlock(&pool.mutex);
        return NULL;
    }
    pthread_mutex_lock(&pool.mutex);
    printf("crawler-worker %d: started\n", worker.number);
    fflush(stdout);
    pthread_mutex_unlock(&pool.mutex);
    while (char *url = claim_document(pool, database)) {
        Source *source = pool.sources.find(url);
        Previous previous;
        Response response(pool.config.max_source_bytes);
        char error[CURL_ERROR_SIZE] = "request failed";
        const char *result = "";
        bool good = source && previous_document(database, url, previous);
        if (good) {
            if (!request_slot(pool)) {
                free(url);
                break;
            }
            pthread_mutex_lock(&pool.mutex);
            ++pool.active;
            if (pool.active > pool.peak)
                pool.peak = pool.active;
            printf("crawler-worker %d: fetching ", worker.number);
            print_article_title(*source);
            printf(" | active_requests: %ld\n  URL: %s\n", pool.active, url);
            fflush(stdout);
            pthread_mutex_unlock(&pool.mutex);
            good = fetch(*source, previous, pool.config, response, error);
            pthread_mutex_lock(&pool.mutex);
            --pool.active;
            pthread_mutex_unlock(&pool.mutex);
            if (good)
                good = save_response(database, *source, previous, response, pool.config, result);
        }
        if (!good && !queue_error(database, url, error, pool.config.retry_delay)) {
            pthread_mutex_lock(&pool.mutex);
            pool.failed = true;
            pthread_mutex_unlock(&pool.mutex);
        }
        pthread_mutex_lock(&pool.mutex);
        ++pool.processed;
        if (!good)
            ++pool.errors;
        printf("%s\t%s\n", good ? result : "error", url);
        printf("crawler-worker %d: %s", worker.number, good ? result : "error");
        if (source) {
            fputs(" — ", stdout);
            print_article_title(*source);
        }
        putchar('\n');
        fflush(stdout);
        if (!good)
            fprintf(stderr, "crawler: %s: %s\n", url, error);
        pthread_mutex_unlock(&pool.mutex);
        free(url);
    }
    pthread_mutex_lock(&pool.mutex);
    printf("crawler-worker %d: stopped\n", worker.number);
    fflush(stdout);
    pthread_mutex_unlock(&pool.mutex);
    return NULL;
}
int run_queue(Database &database, const Sources &sources, const Config &config) {
    Workers pool(sources, config);
    pthread_t threads[32];
    CrawlerWorker workers[32];
    int started = 0;
    for (int i = 0; i < config.workers; ++i) {
        workers[i] = {&pool, i + 1};
        int status = pthread_create(&threads[i], NULL, download_worker, &workers[i]);
        if (status) {
            fprintf(stderr, "Cannot start crawler thread: %s\n", strerror(status));
            pthread_mutex_lock(&pool.mutex);
            pool.failed = true;
            pthread_mutex_unlock(&pool.mutex);
            break;
        }
        ++started;
    }
    for (int i = 0; i < started; ++i)
        pthread_join(threads[i], NULL);
    bson_t query = BSON_INITIALIZER, condition = BSON_INITIALIZER;
    BSON_APPEND_UTF8(&query, "batch", config.batch);
    BSON_APPEND_UTF8(&condition, "$ne", "done");
    BSON_APPEND_DOCUMENT(&query, "state", &condition);
    bson_error_t error = {};
    int64_t pending =
        mongoc_collection_count_documents(database.queue, &query, NULL, NULL, NULL, &error);
    bson_destroy(&query);
    bson_destroy(&condition);
    if (pending < 0)
        database_error(false, error);
    printf(
        "workers: %ld\nstarted_workers: %d\npeak_parallel_requests: %ld\nprocessed: %ld\nerrors: %ld\npending: %lld\n",
        config.workers, started, pool.peak, pool.processed, pool.errors, (long long)pending);
    fflush(stdout);
    return pool.failed || pool.errors || pending < 0 || stop_requested ||
                   (!config.max_pages && pending > 0)
               ? 1
               : 0;
}
#endif
