#ifndef IR_QUOTED_FRAGMENT_H
#define IR_QUOTED_FRAGMENT_H
struct FragmentMatch {
    const char *term;
    int mode;
    char *word = NULL;
    ~FragmentMatch() {
        free(word);
    }
};
void match_fragment_word(const char *token, size_t size, void *state) {
    FragmentMatch &match = *(FragmentMatch *)state;
    if (match.word)
        return;
    char *normalized = normalize_word(token, size, match.mode);
    bool found = !strcmp(normalized, match.term);
    free(normalized);
    if (!found && match.mode && memchr(token, '-', size)) {
        char *parts = duplicate(token, size);
        char *start = parts;
        while (*start) {
            char *end = strchr(start, '-');
            if (end)
                *end = 0;
            normalized = normalize_word(start, strlen(start), match.mode);
            found = found || !strcmp(normalized, match.term);
            free(normalized);
            if (!end)
                break;
            start = end + 1;
        }
        free(parts);
    }
    if (found)
        match.word = duplicate(token, size);
}
bool show_fragment(const char *uri, uint32_t id, const Document &document, const char *term,
                   int mode) {
    IrMongoCorpus corpus(uri, 1, true, id);
    IrArticle article;
    if (!corpus.next(article)) {
        fprintf(stderr, "Не удалось прочитать текст статьи %u из MongoDB\n", id);
        return false;
    }
    if (strcmp(article.url, document.url)) {
        fprintf(stderr, "Статья %u в MongoDB не соответствует документу индекса\n", id);
        return false;
    }
    size_t length = 0;
    char *text = ir_article_text(article, length);
    if (!text)
        return false;
    size_t start = 0;
    while (start < length) {
        while (start < length && (unsigned char)text[start] <= 32)
            ++start;
        if (start == length)
            break;
        size_t end = start;
        while (end < length && (end - start < 300 || (unsigned char)text[end] > 32))
            ++end;
        FragmentMatch match = {term, mode};
        ir_tokenize(std::vector<char>(text + start, text + end), match_fragment_word, &match);
        if (match.word) {
            printf("    В тексте: %s; терм: %s\n    Цитата: «", match.word, term);
            if (start)
                fputs("… ", stdout);
            bool space = false;
            for (size_t i = start; i < end; ++i) {
                if ((unsigned char)text[i] <= 32) {
                    if (!space)
                        putchar(' ');
                    space = true;
                } else {
                    putchar(text[i]);
                    space = false;
                }
            }
            if (end < length)
                fputs(" …", stdout);
            printf("»\n    Источник: %s\n", document.url);
            free(text);
            return true;
        }
        start = end;
    }
    free(text);
    fprintf(stderr,
            "Терм %s не найден в сохранённом тексте статьи %u; проверьте актуальность индекса\n",
            term, id);
    return false;
}
#endif
