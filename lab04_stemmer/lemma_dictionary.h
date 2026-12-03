#ifndef IR_LEMMA_DICTIONARY_H
#define IR_LEMMA_DICTIONARY_H
struct LemmaEntry {
    char *word;
    char *lemma;
    bool ambiguous;
};
class LemmaDictionary {
    LemmaEntry *entries = NULL;
    size_t count = 0, capacity = 0;
    uint64_t checksum = UINT64_C(14695981039346656037);
    char *copy(const char *word) {
        size_t size = strlen(word) + 1;
        char *result = (char *)checked(malloc(size));
        memcpy(result, word, size);
        return result;
    }
    void add(char *word, char *lemma, bool ambiguous) {
        if (count == capacity) {
            capacity = capacity ? capacity * 2 : 256;
            entries = (LemmaEntry *)checked(realloc(entries, capacity * sizeof(LemmaEntry)));
        }
        entries[count++] = {copy(word), copy(lemma), ambiguous};
    }
    void sort(size_t start, size_t end, LemmaEntry *buffer) {
        if (end - start < 2)
            return;
        size_t middle = start + (end - start) / 2;
        sort(start, middle, buffer);
        sort(middle, end, buffer);
        size_t left = start, right = middle;
        for (size_t i = start; i < end; ++i) {
            if (right == end || (left < middle && strcmp(entries[left].word, entries[right].word) <= 0))
                buffer[i] = entries[left++];
            else
                buffer[i] = entries[right++];
        }
        memcpy(entries + start, buffer + start, (end - start) * sizeof(LemmaEntry));
    }
    void merge_duplicates() {
        size_t result = 0;
        for (size_t i = 0; i < count; ++i) {
            if (result && !strcmp(entries[result - 1].word, entries[i].word)) {
                LemmaEntry &previous = entries[result - 1];
                previous.ambiguous = previous.ambiguous || entries[i].ambiguous ||
                                     strcmp(previous.lemma, entries[i].lemma);
                free(entries[i].word);
                free(entries[i].lemma);
            } else
                entries[result++] = entries[i];
        }
        count = result;
    }
    void error(const char *path, const char *message) {
        fprintf(stderr, "Словарь лемм %s: %s\n", path, message);
        exit(2);
    }
public:
    LemmaDictionary() {
        const char *path = getenv("IR_LEMMA_DICTIONARY");
        if (!path || !*path)
            path = "lab04_stemmer/lemma_exceptions.txt";
        FILE *file = fopen(path, "r");
        if (!file)
            error(path, strerror(errno));
        char *line = NULL;
        size_t size = 0;
        unsigned sections = 0;
        ssize_t length;
        while ((length = getline(&line, &size, file)) >= 0) {
            for (ssize_t i = 0; i < length; ++i) {
                checksum ^= (unsigned char)line[i];
                checksum *= UINT64_C(1099511628211);
            }
            if (line[0] == '[') {
                if (!strncmp(line, "[noun]", 6)) sections |= 1;
                else if (!strncmp(line, "[verb]", 6)) sections |= 2;
                else if (!strncmp(line, "[adj]", 5)) sections |= 4;
                else if (!strncmp(line, "[adv]", 5)) sections |= 8;
                else error(path, "неизвестный раздел");
                continue;
            }
            if (!sections)
                continue;
            char *state = NULL;
            char *word = strtok_r(line, " \t\r\n", &state);
            if (!word)
                continue;
            char *lemma = strtok_r(NULL, " \t\r\n", &state);
            if (!lemma)
                error(path, "у словоформы отсутствует лемма");
            bool ambiguous = false;
            for (char *other = strtok_r(NULL, " \t\r\n", &state); other;
                 other = strtok_r(NULL, " \t\r\n", &state))
                ambiguous = ambiguous || strcmp(lemma, other);
            add(word, lemma, ambiguous);
        }
        bool read_error = ferror(file);
        free(line);
        if (fclose(file) || read_error)
            error(path, "ошибка чтения");
        if (sections != 15 || !count)
            error(path, "неполный или пустой словарь WordNet");
        LemmaEntry *buffer = (LemmaEntry *)checked(malloc(count * sizeof(LemmaEntry)));
        sort(0, count, buffer);
        free(buffer);
        merge_duplicates();
    }
    ~LemmaDictionary() {
        for (size_t i = 0; i < count; ++i) {
            free(entries[i].word);
            free(entries[i].lemma);
        }
        free(entries);
    }
    uint64_t signature() const {
        return checksum;
    }
    const char *find(const char *word) const {
        size_t start = 0, end = count;
        while (start < end) {
            size_t middle = start + (end - start) / 2;
            int comparison = strcmp(word, entries[middle].word);
            if (!comparison)
                return entries[middle].ambiguous ? entries[middle].word : entries[middle].lemma;
            if (comparison < 0)
                end = middle;
            else
                start = middle + 1;
        }
        return NULL;
    }
};
#endif
