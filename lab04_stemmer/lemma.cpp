#include "../common/text.h"
#include "../common/text_support.h"

namespace {
#include "lemma_dictionary.h"
LemmaDictionary &lemma_dictionary() {
    static LemmaDictionary dictionary;
    return dictionary;
}
const char *find_lemma(const char *word) {
    LemmaDictionary &dictionary = lemma_dictionary();
    static const char *local[][2] = {
        {"was", "be"}, {"were", "be"}, {"is", "be"}, {"are", "be"},
        {"been", "be"}, {"has", "have"}, {"had", "have"}, {"went", "go"},
        {"gone", "go"}, {"men", "man"}, {"people", "person"}, {"children", "child"},
        {"feet", "foot"}, {"mice", "mouse"}, {"люди", "человек"}, {"людей", "человек"},
        {"дети", "ребенок"}, {"детей", "ребенок"}, {"лет", "год"}, {NULL, NULL}
    };
    for (size_t i = 0; local[i][0]; ++i) {
        if (!strcmp(word, local[i][0]))
            return local[i][1];
    }
    return dictionary.find(word);
}
void lemma_rules(char *token) {
    size_t n = strlen(token);
    if (n > 4 && has_ending(token, "ies")) {
        token[n - 3] = 'y';
        token[n - 2] = 0;
        return;
    }
    if (n > 5 && has_ending(token, "ing")) {
        token[n - 3] = 0;
        n -= 3;
        if (n > 2 && token[n - 1] == token[n - 2] && strchr("bdgmnprt", token[n - 1]))
            token[--n] = 0;
        return;
    }
    if (n > 4 && has_ending(token, "ed")) {
        token[n - 2] = 0;
        n -= 2;
        if (n > 2 && token[n - 1] == token[n - 2] && strchr("bdgmnprt", token[n - 1]))
            token[--n] = 0;
        return;
    }
    if (n > 3 && has_ending(token, "s") && !has_ending(token, "ss") && !has_ending(token, "us") &&
        !has_ending(token, "is") && !has_ending(token, "ics")) {
        if (has_ending(token, "ches") || has_ending(token, "shes") || has_ending(token, "xes"))
            token[n - 2] = 0;
        else
            token[n - 1] = 0;
        return;
    }
    bool ru = false;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)token[i] >= 0xd0) {
            ru = true;
            break;
        }
    if (ru)
        ir_stem(token);
}
}
void ir_lemma(char *token) {
    to_lowercase(token);
    const char *lemma = find_lemma(token);
    if (lemma) {
        if (strlen(lemma) <= strlen(token))
            strcpy(token, lemma);
        return;
    }
    lemma_rules(token);
}
bool ir_lemma_copy(const char *input, char *output, size_t capacity) {
    Buffer normalized;
    normalized.append(input, strlen(input));
    to_lowercase(normalized.data);
    const char *result = find_lemma(normalized.data);
    if (!result) {
        lemma_rules(normalized.data);
        result = normalized.data;
    }
    size_t n = strlen(result);
    if (n >= capacity)
        return false;
    memcpy(output, result, n + 1);
    return true;
}

uint64_t ir_normalization_signature(int mode) {
    if (mode == 1)
        return IR_STEM_SIGNATURE;
    if (mode == 2)
        return IR_LEMMA_SIGNATURE ^ IR_STEM_SIGNATURE ^ lemma_dictionary().signature();
    return 0;
}
