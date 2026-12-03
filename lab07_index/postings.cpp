#include "index.h"
#include "text.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
#include "index_io.h"
#include "normalization.h"
#include "index_reader.h"
struct Token {
    char *word = NULL;
    unsigned count = 0;
    ~Token() {
        free(word);
    }
};
void save_word(const char *text, size_t size, void *state) {
    Token &token = *(Token *)state;
    ++token.count;
    if (!token.word)
        token.word = duplicate(text, size);
}
}

int ir_postings_main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: postings INDEX_DIR WORD\n");
        return 2;
    }
    Token token;
    ir_tokenize(std::vector<char>(argv[2], argv[2] + strlen(argv[2])), save_word, &token);
    if (token.count != 1) {
        fprintf(stderr, "postings: provide one word\n");
        return 2;
    }
    Index index(argv[1]);
    char *term = normalize_word(token.word, strlen(token.word), index.mode);
    Array<uint32_t> *documents = index.find_word(token.word);
    printf("Слово: %s\nТерм индекса: %s\nДокументов с термом: %zu\n", argv[2], term,
           documents->length);
    puts("Первые ID в списке документов:");
    size_t limit = documents->length < 10 ? documents->length : 10;
    for (size_t i = 0; i < limit; ++i)
        printf("%s%u", i ? ", " : "", documents->items[i]);
    putchar('\n');
    for (size_t i = 0; i < limit && i < 3; ++i) {
        uint32_t id = documents->items[i];
        printf("  %u: %s\n", id, index.docs.items[id].title);
    }
    free(term);
    delete documents;
    return ferror(stdout) ? 1 : 0;
}
