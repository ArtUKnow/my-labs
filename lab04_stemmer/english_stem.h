#ifndef IR_LAB04_STEMMER_ENGLISH_STEM_H
#define IR_LAB04_STEMMER_ENGLISH_STEM_H
bool has_vowel(const char *s, size_t n) {
    bool previous_vowel = false;
    for (size_t i = 0; i < n; i++) {
        bool vowel = strchr("aeiou", s[i]) || (s[i] == 'y' && i && !previous_vowel);
        if (vowel)
            return true;
        previous_vowel = vowel;
    }
    return false;
}
unsigned english_measure(const char *s, size_t n) {
    unsigned measure = 0;
    bool previous_vowel = false;
    for (size_t i = 0; i < n; ++i) {
        bool vowel = strchr("aeiou", s[i]) || (s[i] == 'y' && i && !previous_vowel);
        if (previous_vowel && !vowel)
            ++measure;
        previous_vowel = vowel;
    }
    return measure;
}
bool english_short_ending(const char *s, size_t n) {
    bool first = false, second = false, third = false;
    for (size_t i = 0; i < n; ++i) {
        bool vowel = strchr("aeiou", s[i]) || (s[i] == 'y' && i && !third);
        first = second;
        second = third;
        third = vowel;
    }
    return n >= 3 && !first && second && !third && !strchr("wxy", s[n - 1]);
}
#include "porter_rules.h"
bool english_last_vowel(const char *word, size_t size) {
    bool vowel = false;
    for (size_t i = 0; i < size; ++i)
        vowel = strchr("aeiou", word[i]) || (word[i] == 'y' && i && !vowel);
    return vowel;
}
void porter_replace(char *word, const PorterRule *rules, unsigned minimum) {
    size_t size = strlen(word), longest = 0;
    const PorterRule *selected = NULL;
    for (size_t i = 0; rules[i].ending; ++i) {
        size_t length = strlen(rules[i].ending);
        if (length > longest && length <= size && !strcmp(word + size - length, rules[i].ending)) {
            selected = rules + i;
            longest = length;
        }
    }
    if (!selected)
        return;
    size_t base = size - longest;
    if (!strcmp(selected->ending, "ion") && (!base || !strchr("st", word[base - 1])))
        return;
    if (english_measure(word, base) > minimum)
        strcpy(word + base, selected->replacement);
}
void stem_english(char *s) {
    size_t n = strlen(s);
    if (!n)
        return;
    if (has_ending(s, "sses"))
        s[n - 2] = 0;
    else if (has_ending(s, "ies"))
        s[n - 2] = 0;
    else if (!has_ending(s, "ss") && has_ending(s, "s"))
        s[n - 1] = 0;
    n = strlen(s);
    bool removed = false;
    if (has_ending(s, "eed")) {
        if (english_measure(s, n - 3))
            s[--n] = 0;
    } else if (has_ending(s, "ing") && has_vowel(s, n - 3)) {
        n -= 3;
        removed = true;
    } else if (has_ending(s, "ed") && has_vowel(s, n - 2)) {
        n -= 2;
        removed = true;
    }
    if (removed) {
        s[n] = 0;
        if (has_ending(s, "at") || has_ending(s, "bl") || has_ending(s, "iz"))
            s[n++] = 'e';
        else if (n >= 2 && s[n - 1] == s[n - 2] && !english_last_vowel(s, n) && !strchr("lsz", s[n - 1]))
            --n;
        else if (english_measure(s, n) == 1 && english_short_ending(s, n))
            s[n++] = 'e';
        s[n] = 0;
    }
    n = strlen(s);
    if (n && s[n - 1] == 'y' && has_vowel(s, n - 1))
        s[n - 1] = 'i';
    porter_replace(s, porter_step2, 0);
    porter_replace(s, porter_step3, 0);
    porter_replace(s, porter_step4, 1);
    n = strlen(s);
    if (n && s[n - 1] == 'e') {
        unsigned measure = english_measure(s, n - 1);
        if (measure > 1 || (measure == 1 && !english_short_ending(s, n - 1)))
            s[--n] = 0;
    }
    if (n >= 2 && s[n - 1] == 'l' && s[n - 2] == 'l' && english_measure(s, n) > 1)
        s[n - 1] = 0;
}
#endif
