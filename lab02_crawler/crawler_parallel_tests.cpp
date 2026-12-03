#include "crawler.h"
#include <mongoc/mongoc.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
namespace {
void serve_parallel(int server) {
    alarm(20);
    bool seen[8] = {};
    for (int wave = 0; wave < 2; ++wave) {
        int clients[4];
        for (int i = 0; i < 4; ++i) {
            clients[i] = accept(server, NULL, NULL);
            if (clients[i] < 0)
                _exit(10);
            char request[4096];
            size_t size = 0;
            while (size + 1 < sizeof request) {
                ssize_t n = read(clients[i], request + size, sizeof request - size - 1);
                if (n <= 0)
                    _exit(11);
                size += n;
                request[size] = 0;
                if (strstr(request, "\r\n\r\n"))
                    break;
            }
            int id = -1;
            if (sscanf(request, "GET /article-%d.xml", &id) != 1 || id < 0 || id >= 8 || seen[id])
                _exit(12);
            seen[id] = true;
        }
        const char *response = "HTTP/1.1 200 OK\r\nContent-Type: application/xml\r\nETag: "
                               "\"v1\"\r\nContent-Length: 3\r\nConnection: close\r\n\r\nabc";
        for (int i = 0; i < 4; ++i) {
            size_t sent = 0, n = strlen(response);
            while (sent < n) {
                ssize_t count = write(clients[i], response + sent, n - sent);
                if (count <= 0)
                    _exit(13);
                sent += count;
            }
            close(clients[i]);
        }
    }
    for (bool found : seen)
        if (!found)
            _exit(14);
    _exit(0);
}
bool seed_articles(mongoc_client_t *client, const char *database, unsigned port) {
    mongoc_collection_t *collection = mongoc_client_get_collection(client, database, "articles");
    unsigned char gzip[100];
    z_stream stream = {};
    bool good =
        deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 31, 8, Z_DEFAULT_STRATEGY) == Z_OK;
    if (!good) {
        mongoc_collection_destroy(collection);
        return false;
    }
    stream.next_in = (Bytef *)"abc";
    stream.avail_in = 3;
    stream.next_out = gzip;
    stream.avail_out = sizeof gzip;
    good = deflate(&stream, Z_FINISH) == Z_STREAM_END;
    size_t gzip_size = stream.total_out;
    deflateEnd(&stream);
    for (int i = 0; good && i < 8; ++i) {
        bson_t doc = BSON_INITIALIZER;
        char url[160], record[160], id[20];
        snprintf(url, sizeof url, "http://127.0.0.1:%u/article-%d.xml", port, i);
        snprintf(record, sizeof record, "http://127.0.0.1:%u/record/%d", port, i);
        snprintf(id, sizeof id, "%d", i);
        BSON_APPEND_INT64(&doc, "_id", i);
        BSON_APPEND_UTF8(&doc, "record_id", id);
        BSON_APPEND_UTF8(&doc, "url", record);
        BSON_APPEND_UTF8(&doc, "title", "Parallel fixture");
        BSON_APPEND_UTF8(&doc, "journal", "Test journal");
        BSON_APPEND_UTF8(&doc, "source_format", "xml");
        BSON_APPEND_UTF8(&doc, "xml_url", url);
        BSON_APPEND_UTF8(&doc, "pdf_url", "");
        BSON_APPEND_BINARY(&doc, "text_gzip", BSON_SUBTYPE_BINARY, gzip, gzip_size);
        bson_error_t error = {};
        good = mongoc_collection_insert_one(collection, &doc, NULL, NULL, &error);
        if (!good)
            fprintf(stderr, "Seed fixture: %s\n", error.message);
        bson_destroy(&doc);
    }
    mongoc_collection_destroy(collection);
    return good;
}
}
int ir_crawler_parallel_tests() {
    mongoc_init();
    char name[96];
    snprintf(name, sizeof name, "mai_parallel_test_%ld", (long)getpid());
    mongoc_client_t *client =
        mongoc_client_new("mongodb://127.0.0.1:27017/?serverSelectionTimeoutMS=5000");
    int server = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bool good =
        server >= 0 && !bind(server, (sockaddr *)&address, sizeof address) && !listen(server, 8);
    socklen_t length = sizeof address;
    if (good)
        good = !getsockname(server, (sockaddr *)&address, &length);
    if (good)
        good = seed_articles(client, name, ntohs(address.sin_port));
    pid_t child = -1;
    if (good) {
        child = fork();
        if (!child)
            serve_parallel(server);
        if (child < 0)
            good = false;
    }
    char config[] = "/tmp/mai-parallel-config-XXXXXX";
    int fd = mkstemp(config);
    FILE *file = fd < 0 ? NULL : fdopen(fd, "w");
    if (!file)
        good = false;
    if (file) {
        fprintf(file,
                "db:\n  name: %s\nlogic:\n  workers: 4\n  delay: 0\n  timeout: 3\n  max_pages: 4\n "
                " recrawl_after: 86400\ncorpus:\n  mongodb: mongodb://127.0.0.1:27017/%s\n  "
                "include_landing: false\n",
                name, name);
        if (fclose(file))
            good = false;
    }
    char *args[] = {(char *)"crawl", config};
    if (good)
        good = ir_crawler_main(2, args) == 0;
    if (good) {
        mongoc_collection_t *queue = mongoc_client_get_collection(client, name, "raw_queue");
        bson_t filter = BSON_INITIALIZER, state = BSON_INITIALIZER, set = BSON_INITIALIZER;
        BSON_APPEND_UTF8(&filter, "state", "pending");
        BSON_APPEND_UTF8(&state, "state", "inflight");
        BSON_APPEND_DOCUMENT(&set, "$set", &state);
        bson_error_t error = {};
        good = mongoc_collection_update_one(queue, &filter, &set, NULL, NULL, &error);
        bson_destroy(&filter);
        bson_destroy(&state);
        bson_destroy(&set);
        mongoc_collection_destroy(queue);
    }
    if (good)
        good = ir_crawler_main(2, args) == 0;
    if (child > 0) {
        if (!good)
            kill(child, SIGTERM);
        int status = 0;
        waitpid(child, &status, 0);
        good = good && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    }
    if (server >= 0)
        close(server);
    unlink(config);
    mongoc_collection_t *docs = mongoc_client_get_collection(client, name, "raw_documents");
    bson_t query = BSON_INITIALIZER;
    bson_error_t error = {};
    good = good && mongoc_collection_count_documents(docs, &query, NULL, NULL, NULL, &error) == 8;
    bson_destroy(&query);
    mongoc_collection_destroy(docs);
    mongoc_database_t *db = mongoc_client_get_database(client, name);
    if (!mongoc_database_drop(db, &error))
        good = false;
    mongoc_database_destroy(db);
    mongoc_client_destroy(client);
    fprintf(stderr,
            "parallel crawler: four overlapping HTTP requests, exact max_pages, eight unique "
            "resources and inflight recovery: %s\n",
            good ? "OK" : "FAILED");
    return good ? 0 : 1;
}
