#include "crawler.h"
#include "mongo_corpus.h"
#include <pthread.h>
#include <ctype.h>
#include <curl/curl.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <signal.h>
#include <mongoc/mongoc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>
#ifdef __APPLE__
#include <CommonCrypto/CommonDigest.h>
#else
#include <openssl/sha.h>
#endif

namespace {
#include "crawler_database.h"

volatile sig_atomic_t stop_requested = 0;
void request_stop(int) {
    stop_requested = 1;
}
#include "crawler_workers.h"

}

int ir_crawler_main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: crawl CONFIG.yaml\n");
        return 2;
    }
    Config config;
    if (!read_config(argv[1], config))
        return 2;
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        return 1;
    Sources sources;
    if (!read_sources(config, sources)) {
        fprintf(stderr, "crawler: cannot read source manifest\n");
        curl_global_cleanup();
        return 1;
    }
    mongoc_init();
    Text batch;
    for (size_t i = 0; i < sources.size; ++i)
        if (!batch.add(sources.items[i]->url, strlen(sources.items[i]->url) + 1)) {
            curl_global_cleanup();
            return 1;
        }
    sha256(batch.data, batch.size, config.batch);
    Database database;
    int result = 1;
    if (open_database(config, database) && plan_queue(database, sources, config)) {
        stop_requested = 0;
        void (*old_int)(int) = signal(SIGINT, request_stop);
        void (*old_term)(int) = signal(SIGTERM, request_stop);
        result = run_queue(database, sources, config);
        signal(SIGINT, old_int);
        signal(SIGTERM, old_term);
    }
    curl_global_cleanup();
    return result;
}
