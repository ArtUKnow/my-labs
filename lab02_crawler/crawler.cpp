#include "crawler.h"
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
int run_queue(Database &database, const Sources &sources, const Config &config) {
    long processed=0,errors=0;bool good=true;
    while(!stop_requested&&(!config.max_pages||processed<config.max_pages)){
        bson_t query=BSON_INITIALIZER,deadline=BSON_INITIALIZER,opts=BSON_INITIALIZER,sort=BSON_INITIALIZER;
        bson_t ids=BSON_INITIALIZER,scope=BSON_INITIALIZER;for(size_t i=0;i<sources.size;++i){char key[32];snprintf(key,sizeof key,"%zu",i);BSON_APPEND_UTF8(&ids,key,sources.items[i]->url);}BSON_APPEND_ARRAY(&scope,"$in",&ids);BSON_APPEND_DOCUMENT(&query,"_id",&scope);bson_destroy(&ids);bson_destroy(&scope);
        BSON_APPEND_UTF8(&query,"state","pending");BSON_APPEND_INT64(&deadline,"$lte",time(NULL));BSON_APPEND_DOCUMENT(&query,"next_attempt",&deadline);
        BSON_APPEND_INT32(&sort,"planned_at",1);BSON_APPEND_INT32(&sort,"_id",1);BSON_APPEND_DOCUMENT(&opts,"sort",&sort);BSON_APPEND_INT64(&opts,"limit",1);
        mongoc_cursor_t *cursor=mongoc_collection_find_with_opts(database.queue,&query,&opts,NULL);const bson_t *doc=NULL;
        char *url=mongoc_cursor_next(cursor,&doc)?copy_text(string_value(doc,"_id")):NULL;
        bson_error_t error_db={};good=!mongoc_cursor_error(cursor,&error_db);mongoc_cursor_destroy(cursor);bson_destroy(&query);bson_destroy(&deadline);bson_destroy(&opts);bson_destroy(&sort);
        if(!database_error(good,error_db))return 1;if(!url)break;
        Source *source=sources.find(url);if(!source){free(url);return 1;}
        bson_t filter=BSON_INITIALIZER,state=BSON_INITIALIZER;BSON_APPEND_UTF8(&filter,"_id",url);BSON_APPEND_UTF8(&state,"state","inflight");good=update(database.queue,&filter,&state);bson_destroy(&filter);bson_destroy(&state);if(!good){free(url);return 1;}
        Previous previous;
        Response response((size_t)config.max_source_bytes);
        char error[CURL_ERROR_SIZE] = "request failed";
        const char *result = "";
        good = previous_document(database, url, previous);
        if (good && fetch(*source, previous, config, response, error) &&
            save_response(database, *source, previous, response, config, result)) {
            printf("%s\t%s\n", result, url);
        } else {
            ++errors;
            fprintf(stderr, "crawler: %s: %s\n", url, error);
            if (!queue_error(database, url, error, config.retry_delay)) {
                free(url);
                return 1;
            }
        }
        free(url);
        ++processed;
        if (config.delay > 0) {
            struct timespec pause = {(time_t)config.delay,
                                     (long)((config.delay - (time_t)config.delay) * 1000000000)};
            nanosleep(&pause, NULL);
        }
    }
    bson_t query=BSON_INITIALIZER,condition=BSON_INITIALIZER;BSON_APPEND_UTF8(&condition,"$ne","done");BSON_APPEND_DOCUMENT(&query,"state",&condition);bson_error_t error_db={};int64_t pending=mongoc_collection_count_documents(database.queue,&query,NULL,NULL,NULL,&error_db);bson_destroy(&query);bson_destroy(&condition);
    if(pending<0)database_error(false,error_db);
    printf("processed: %ld\nerrors: %ld\npending: %lld\n", processed, errors, (long long)pending);
    return errors || pending < 0 || (!config.max_pages && pending > 0) ? 1 : 0;
}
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
