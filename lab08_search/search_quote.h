#ifndef IR_SEARCH_QUOTE_H
#define IR_SEARCH_QUOTE_H
struct QuoteWords {
    Array<char *> terms;
    int mode;
    QuoteWords(int normalization) : mode(normalization) {
    }
    void add(const char *word) {
        char *term = normalize_word(word, strlen(word), mode);
        for (size_t i = 0; i < terms.length; ++i) {
            if (!strcmp(term, terms.items[i])) {
                free(term);
                return;
            }
        }
        terms.add(term);
    }
    ~QuoteWords() {
        for (size_t i = 0; i < terms.length; ++i)
            free(terms.items[i]);
    }
};
struct QuoteMatch {
    const QuoteWords &words;
    bool *seen;
    size_t count, score;
    Array<char *> matches;
    QuoteMatch(const QuoteWords &query) : words(query), count(0), score(0) {
        seen = (bool *)allocate(words.terms.length * sizeof(bool));
        memset(seen, 0, words.terms.length * sizeof(bool));
    }
    ~QuoteMatch() {
        free(seen);
        for (size_t i = 0; i < matches.length; ++i)
            free(matches.items[i]);
    }
    bool check(const char *token, size_t size) {
        char *term = normalize_word(token, size, words.mode);
        bool found = false;
        for (size_t i = 0; i < words.terms.length; ++i) {
            if (strcmp(term, words.terms.items[i]))
                continue;
            found = true;
            if (!seen[i]) {
                seen[i] = true;
                ++count;
                score += strlen(words.terms.items[i]);
            }
        }
        free(term);
        return found;
    }
};
void match_quote_token(const char *token, size_t size, void *state) {
    QuoteMatch &match = *(QuoteMatch *)state;
    bool found = match.check(token, size);
    if (match.words.mode && memchr(token, '-', size)) {
        size_t start = 0;
        for (size_t i = 0; i <= size; ++i) {
            if (i == size || token[i] == '-') {
                if (i > start)
                    found = match.check(token + start, i - start) || found;
                start = i + 1;
            }
        }
    }
    if (found)
        match.matches.add(duplicate(token, size));
}
bool quote_sentence_end(const char *text, size_t position, size_t length) {
    char punctuation = text[position];
    if (punctuation == '\n' && position + 1 < length && text[position + 1] == '\n')
        return true;
    if (punctuation != '.' && punctuation != '!' && punctuation != '?')
        return false;
    size_t next = position + 1;
    while (next < length && strchr("\"')]}", text[next]))
        ++next;
    if (next < length && (unsigned char)text[next] > 32)
        return false;
    if (punctuation != '.')
        return true;
    size_t start = position;
    while (start && ((text[start - 1] >= 'A' && text[start - 1] <= 'Z') ||
                     (text[start - 1] >= 'a' && text[start - 1] <= 'z')))
        --start;
    size_t size = position - start;
    if (size == 1)
        return false;
    const char *abbreviations[] = {"Eq", "eq", "Eqs", "eqs", "Fig", "fig", "Figs", "figs",
                                    "Dr", "Prof", "Mr", "Mrs", "al"};
    for (const char *word : abbreviations) {
        if (strlen(word) == size && !memcmp(text + start, word, size))
            return false;
    }
    return true;
}
void quote_range(const char *text, size_t length, const QuoteWords &words,
                 size_t &best_start, size_t &best_end) {
    size_t best_count = 0, best_score = 0;
    best_start = best_end = 0;
    for (size_t start = 0; start < length;) {
        while (start < length && (unsigned char)text[start] <= 32)
            ++start;
        if (start == length)
            break;
        size_t end = start;
        while (end < length) {
            if (quote_sentence_end(text, end, length)) {
                ++end;
                while (end < length && strchr("\"')]}", text[end]))
                    ++end;
                break;
            }
            ++end;
        }
        QuoteMatch match(words);
        ir_tokenize(std::vector<char>(text + start, text + end), match_quote_token, &match);
        if (!best_end || match.count > best_count ||
            (match.count == best_count && match.score > best_score)) {
            best_start = start;
            best_end = end;
            best_count = match.count;
            best_score = match.score;
        }
        if (best_count == words.terms.length)
            break;
        start = end;
    }
}
void write_search_quote(const char *uri, uint32_t id, const char *url,
                        const QuoteWords &words) {
    IrMongoCorpus reader(uri, 1, true, id);
    IrArticle article;
    const char *error = NULL;
    char *text = NULL;
    size_t length = 0;
    if (!reader.next(article))
        error = reader.good() ? "Статья отсутствует в корпусе" : "Не удалось прочитать корпус";
    else if (strcmp(article.url, url))
        error = "Статья в MongoDB не соответствует индексу";
    else {
        text = ir_article_text(article, length);
        if (!text)
            error = "Не удалось распаковать текст статьи";
        else if (!length)
            error = "Текст статьи пуст";
    }
    if (error) {
        fputs(",\"quote_error\":", stdout);
        json_string(stdout, error);
        free(text);
        return;
    }
    size_t start, end;
    quote_range(text, length, words, start, end);
    char *quote = duplicate(text + start, end - start);
    QuoteMatch match(words);
    ir_tokenize(std::vector<char>(quote, quote + end - start), match_quote_token, &match);
    fputs(",\"quote\":", stdout);
    json_string(stdout, quote);
    fputs(",\"quote_matches\":\"", stdout);
    for (size_t i = 0; i < match.matches.length; ++i) {
        if (i)
            putchar(' ');
        const unsigned char *p = (const unsigned char *)match.matches.items[i];
        for (; *p; ++p) {
            if (*p == '"' || *p == '\\')
                putchar('\\');
            if (*p < 32)
                printf("\\u%04x", *p);
            else
                putchar(*p);
        }
    }
    putchar('"');
    free(quote);
    free(text);
}
#endif
