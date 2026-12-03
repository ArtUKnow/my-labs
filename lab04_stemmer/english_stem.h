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
void stem_english(char *s) {
    size_t n = strlen(s);
    if (characters(s) <= 2)
        return;
    if (has_ending(s, "sses"))
        s[n - 2] = 0;
    else if (has_ending(s, "ies"))
        s[n - 2] = 0;
    else if (!has_ending(s, "ss") && has_ending(s, "s"))
        s[n - 1] = 0;
    n = strlen(s);
    size_t count = characters(s);
    bool removed = false;
    if (has_ending(s, "eed")) {
        if (english_measure(s, n - 3))
            s[--n] = 0;
    } else if (count > 3 && has_ending(s, "ing") && has_vowel(s, n - 3)) {
        n -= 3;
        removed = true;
    } else if (count > 2 && has_ending(s, "ed") && has_vowel(s, n - 2)) {
        n -= 2;
        removed = true;
    }
    if (removed) {
        s[n] = 0;
        if (has_ending(s, "at") || has_ending(s, "bl") || has_ending(s, "iz"))
            s[n++] = 'e';
        else if (n >= 2 && s[n - 1] == s[n - 2] && !strchr("aeiouylsz", s[n - 1]))
            --n;
        else if (english_measure(s, n) == 1 && english_short_ending(s, n))
            s[n++] = 'e';
        s[n] = 0;
    }
    n = strlen(s);
    if (characters(s) > 4 && has_ending(s, "ly"))
        s[n - 2] = 0;
    n = strlen(s);
    if (characters(s) > 6 && has_ending(s, "ness"))
        s[n - 4] = 0;
    n = strlen(s);
    if (characters(s) > 7 && has_ending(s, "ment"))
        s[n - 4] = 0;
    n = strlen(s);
    if (characters(s) > 6 && has_ending(s, "tion"))
        s[n - 3] = 0;
    n = strlen(s);
    if (n > 2 && s[n - 1] == 'y' && has_vowel(s, n - 1))
        s[n - 1] = 'i';
}
#endif
