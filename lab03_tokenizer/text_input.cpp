#include "text_input.h"
#include "../common/mongo_corpus.h"
#include <limits.h>
#include <zlib.h>

bool ir_tokenizer_read(FILE *input, std::vector<char> &text) {
    text.clear();
    char bytes[65536];
    size_t size;
    while ((size = fread(bytes, 1, sizeof(bytes), input)))
        text.insert(text.end(), bytes, bytes + size);
    if (ferror(input)) {
        perror("tokenizer input");
        text.clear();
        return false;
    }
    return true;
}

bool ir_tokenizer_read_document(const char *path, std::vector<char> &text) {
    text.clear();
    gzFile input = gzopen(path, "rb");
    if (!input) {
        fprintf(stderr, "cannot open document %s\n", path);
        return false;
    }
    char bytes[65536];
    int size;
    while ((size = gzread(input, bytes, sizeof(bytes))) > 0)
        text.insert(text.end(), bytes, bytes + size);
    bool good = size == 0;
    if (!good) {
        int error;
        fprintf(stderr, "cannot read document %s: %s\n", path, gzerror(input, &error));
    }
    if (gzclose(input) != Z_OK) {
        fprintf(stderr, "cannot close document %s\n", path);
        good = false;
    }
    if (!good)
        text.clear();
    return good;
}

bool ir_tokenizer_read_article(const IrArticle &article, std::vector<char> &text) {
    text.clear();
    if (article.gzip_size > UINT_MAX) {
        fprintf(stderr, "article gzip is too large\n");
        return false;
    }
    z_stream stream = {};
    int status = inflateInit2(&stream, 31);
    if (status != Z_OK) {
        fprintf(stderr, "cannot initialize article gzip: %d\n", status);
        return false;
    }
    stream.next_in = (Bytef *)article.gzip;
    stream.avail_in = (uInt)article.gzip_size;
    while (status == Z_OK) {
        size_t start = text.size();
        text.resize(start + 65536);
        stream.next_out = (Bytef *)text.data() + start;
        stream.avail_out = 65536;
        status = inflate(&stream, Z_NO_FLUSH);
        text.resize(start + 65536 - stream.avail_out);
    }
    bool good = status == Z_STREAM_END && stream.avail_in == 0;
    inflateEnd(&stream);
    if (!good) {
        fprintf(stderr, "invalid article gzip\n");
        text.clear();
    }
    return good;
}
