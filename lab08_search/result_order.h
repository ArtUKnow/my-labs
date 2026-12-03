#ifndef IR_RESULT_ORDER_H
#define IR_RESULT_ORDER_H
struct QueryScoreWord {
    const char *exact;
    char *normalized;
};
struct TitleScore {
    Array<QueryScoreWord> *words;
    unsigned char *matches;
    int mode;
};
struct ScoredDocument {
    uint32_t id;
    unsigned score;
};
void score_title_word(const char *token, size_t size, void *state) {
    TitleScore &context = *(TitleScore *)state;
    char *normalized = normalize_word(token, size, context.mode);
    for (size_t i = 0; i < context.words->length; ++i) {
        QueryScoreWord &word = context.words->items[i];
        unsigned char score = !strcmp(token, word.exact)             ? 2
                              : !strcmp(normalized, word.normalized) ? 1
                                                                     : 0;
        if (score > context.matches[i])
            context.matches[i] = score;
    }
    free(normalized);
}
bool document_before(const ScoredDocument &a, const ScoredDocument &b) {
    return a.score > b.score || (a.score == b.score && a.id < b.id);
}
void sort_documents(ScoredDocument *items, ScoredDocument *temporary, size_t start, size_t end) {
    if (end - start < 2)
        return;
    size_t middle = start + (end - start) / 2;
    sort_documents(items, temporary, start, middle);
    sort_documents(items, temporary, middle, end);
    size_t i = start, j = middle, position = start;
    while (i < middle && j < end)
        temporary[position++] = document_before(items[i], items[j]) ? items[i++] : items[j++];
    while (i < middle)
        temporary[position++] = items[i++];
    while (j < end)
        temporary[position++] = items[j++];
    for (i = start; i < end; ++i)
        items[i] = temporary[i];
}
void order_results(Index &index, const Array<QueryWord> &tokens, Array<uint32_t> &results) {
    if (results.length < 2)
        return;
    Array<QueryScoreWord> words;
    for (size_t i = 0; i < tokens.length; ++i) {
        const QueryWord &token = tokens.items[i];
        if (token.kind != TERM || !token.positive)
            continue;
        bool duplicate_word = false;
        for (size_t j = 0; j < words.length; ++j)
            duplicate_word |= !strcmp(words.items[j].exact, token.text);
        if (!duplicate_word)
            words.add(QueryScoreWord{token.text,
                                     normalize_word(token.text, strlen(token.text), index.mode)});
    }
    if (!words.length)
        return;
    unsigned char *matches = (unsigned char *)allocate(words.length);
    TitleScore context = {&words, matches, index.mode};
    Array<ScoredDocument> scored;
    std::vector<char> title_text;
    for (size_t i = 0; i < results.length; ++i) {
        uint32_t id = results.items[i];
        const char *title = index.docs.items[id].title;
        title_text.assign(title, title + strlen(title));
        memset(matches, 0, words.length);
        ir_tokenize(title_text, score_title_word, &context);
        unsigned score = 0;
        for (size_t j = 0; j < words.length; ++j)
            score += matches[j];
        scored.add(ScoredDocument{id, score});
    }
    ScoredDocument *temporary = (ScoredDocument *)allocate(scored.length * sizeof(ScoredDocument));
    sort_documents(scored.items, temporary, 0, scored.length);
    for (size_t i = 0; i < results.length; ++i)
        results.items[i] = scored.items[i].id;
    free(temporary);
    free(matches);
    for (size_t i = 0; i < words.length; ++i)
        free(words.items[i].normalized);
}
#endif
