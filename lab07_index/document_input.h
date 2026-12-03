#ifndef IR_LAB07_INDEX_DOCUMENT_INPUT_H
#define IR_LAB07_INDEX_DOCUMENT_INPUT_H
struct BuildContext {
    WordMap *map;
    uint32_t doc;
    int mode;
    uint64_t tokens, block_tokens;
};
inline void add_token(const char *token, size_t n, void *state) {
    BuildContext &c = *(BuildContext *)state;
    char *word = normalize_word(token, n, c.mode);
    if (*word)
        c.map->add(word, c.doc);
    free(word);
    if (c.mode && memchr(token, '-', n)) {
        char *parts = duplicate(token, n);
        char *start = parts;
        while (*start) {
            char *end = strchr(start, '-');
            if (end)
                *end = 0;
            char *part = normalize_word(start, strlen(start), c.mode);
            if (*part)
                c.map->add(part, c.doc);
            free(part);
            ++c.block_tokens;
            if (!end)
                break;
            start = end + 1;
        }
        free(parts);
    }
    ++c.tokens;
    ++c.block_tokens;
}
inline char *field(char *&cursor) {
    if (!cursor)
        return 0;
    char *start = cursor;
    char *end = strchr(cursor, '\t');
    if (end) {
        *end = 0;
        cursor = end + 1;
    } else
        cursor = 0;
    return start;
}

#endif
