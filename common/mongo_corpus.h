#ifndef IR_MONGO_CORPUS_H
#define IR_MONGO_CORPUS_H
#include <stddef.h>
#include <stdint.h>
struct IrArticle {
    uint32_t id;
    const char *url, *title, *journal, *record_id, *xml_url, *pdf_url, *source_format, *doi;
    int year;
    const unsigned char *gzip;
    size_t gzip_size;
    uint64_t source_bytes, source_words;
};
struct IrMongoCorpus {
    void *state;
    IrMongoCorpus(const char *uri, uint64_t limit = 0, bool content = true,
                  int64_t article_id = -1);
    ~IrMongoCorpus();
    bool next(IrArticle &article);
    bool good() const;
};
bool ir_mongo_uri(const char *source);
char *ir_article_text(const IrArticle &article, size_t &length);
uint64_t ir_mongo_count(const char *uri);
int ir_mongo_stats_main(int argc, char **argv);
int ir_mongo_catalog_main(int argc, char **argv);
#endif
