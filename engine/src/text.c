#include <string.h>

#include "engine.h"

int word_equals(const char *s, int len, const char *word)
{
    int i = 0;
    for (; i < len; i++) {
        char c = s[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (word[i] != c) return 0;
    }
    return word[i] == 0;
}

double pow10_exact(int p)
{
    double r = 1;
    while (p-- > 0) r *= 10;
    return r;
}

void text_append_n(text_buffer *t, const char *s, int n)
{
    for (int i = 0; i < n; i++) {
        if (t->len + 1 < t->cap) {
            t->data[t->len++] = s[i];
        } else {
            t->overflow = 1;
        }
    }
    if (t->cap > 0) t->data[t->len] = 0;
}

void text_append(text_buffer *t, const char *s) { text_append_n(t, s, (int)strlen(s)); }

void text_append_int(text_buffer *t, int64_t v, int min_digits)
{
    char digits[24];
    int n = 0;
    uint64_t x = v < 0 ? (uint64_t)0 - (uint64_t)v : (uint64_t)v;
    do {
        digits[n++] = (char)('0' + x % 10);
        x /= 10;
    } while (x);
    while (n < min_digits && n < 20) digits[n++] = '0';
    if (v < 0) text_append_n(t, "-", 1);
    while (n > 0) text_append_n(t, &digits[--n], 1);
}
