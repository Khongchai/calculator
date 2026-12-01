#include <math.h>
#include <string.h>

#include "engine.h"

enum special_kind { SPECIAL_NONE, SPECIAL_CURRENCY, SPECIAL_OPERATOR, SPECIAL_DEGREE, SPECIAL_PI, SPECIAL_SPACE, SPECIAL_ELLIPSIS };

static int match_special(const char *s, int i, int len, int *width, int *op, const char **code)
{
    static const struct {
        const char *bytes;
        int kind;
        int op;
        const char *code;
    } specials[] = {
        {"\xE2\x82\xAC", SPECIAL_CURRENCY, 0, "EUR"}, {"\xC2\xA3", SPECIAL_CURRENCY, 0, "GBP"},
        {"\xC2\xA5", SPECIAL_CURRENCY, 0, "JPY"},     {"\xE0\xB8\xBF", SPECIAL_CURRENCY, 0, "THB"},
        {"\xC3\x97", SPECIAL_OPERATOR, '*', 0},       {"\xC3\xB7", SPECIAL_OPERATOR, '/', 0},
        {"\xE2\x88\x92", SPECIAL_OPERATOR, '-', 0},   {"\xE2\x80\x93", SPECIAL_OPERATOR, '-', 0},
        {"\xC2\xB7", SPECIAL_OPERATOR, '*', 0},       {"\xC2\xB0", SPECIAL_DEGREE, 0, 0},
        {"\xCF\x80", SPECIAL_PI, 0, 0},               {"\xC2\xA0", SPECIAL_SPACE, 0, 0},
        {"\xE2\x80\xAF", SPECIAL_SPACE, 0, 0},        {"\xE2\x80\x89", SPECIAL_SPACE, 0, 0},
        {"\xE2\x80\xA6", SPECIAL_ELLIPSIS, 0, 0},
    };
    for (size_t k = 0; k < sizeof specials / sizeof specials[0]; k++) {
        int n = (int)strlen(specials[k].bytes);
        if (i + n <= len && memcmp(s + i, specials[k].bytes, (size_t)n) == 0) {
            *width = n;
            *op = specials[k].op;
            *code = specials[k].code;
            return specials[k].kind;
        }
    }
    return SPECIAL_NONE;
}

static int utf8_width(unsigned char c)
{
    if (c < 0xC0) return 1;
    if (c < 0xE0) return 2;
    if (c < 0xF0) return 3;
    return 4;
}

static int digit_value(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 99;
}

static void accumulate(uint64_t *mantissa, int *exponent, int digit, int fractional)
{
    if (*mantissa < 100000000000000000ULL) {
        *mantissa = *mantissa * 10 + (uint64_t)digit;
        if (fractional) (*exponent)--;
    } else if (!fractional) {
        (*exponent)++;
    }
}

static double compose(uint64_t mantissa, int exponent)
{
    double m = (double)mantissa;
    if (exponent == 0 || mantissa == 0) return m;
    if (exponent > 0 && exponent <= 22) return m * pow10_exact(exponent);
    if (exponent < 0 && exponent >= -22 && mantissa < (1ULL << 53)) return m / pow10_exact(-exponent);
    return m * pow(10, exponent);
}

static int lex_radix(const char *s, int i, int len, token *t)
{
    if (s[i] != '0' || i + 2 >= len) return 0;
    char x = (char)(s[i + 1] | 0x20);
    int radix = x == 'x' ? 16 : x == 'b' ? 2 : x == 'o' ? 8 : 0;
    if (!radix || digit_value(s[i + 2]) >= radix) return 0;
    double v = 0;
    int j = i + 2;
    while (j < len && digit_value(s[j]) < radix) {
        v = v * radix + digit_value(s[j]);
        j++;
    }
    if (j < len && (char_is_letter(s[j]) || char_is_digit(s[j]))) return 0;
    t->kind = T_NUM;
    t->number = v;
    return j;
}

static int lex_number(const char *s, int i, int len, token *t)
{
    int radix_end = lex_radix(s, i, len, t);
    if (radix_end) return radix_end;
    uint64_t mantissa = 0;
    int exponent = 0;
    int integer_digits = 0;
    int plain = 1;
    int j = i;
    while (j < len && char_is_digit(s[j])) {
        accumulate(&mantissa, &exponent, s[j] - '0', 0);
        integer_digits++;
        j++;
    }
    if (integer_digits >= 1 && integer_digits <= 3) {
        while (j + 3 < len && s[j] == ',' && char_is_digit(s[j + 1]) && char_is_digit(s[j + 2]) &&
               char_is_digit(s[j + 3]) && (j + 4 >= len || !char_is_digit(s[j + 4]))) {
            for (int k = 1; k <= 3; k++) accumulate(&mantissa, &exponent, s[j + k] - '0', 0);
            integer_digits += 3;
            j += 4;
        }
    }
    if (j + 1 < len && s[j] == '.' && char_is_digit(s[j + 1])) {
        plain = 0;
        j++;
        while (j < len && char_is_digit(s[j])) {
            accumulate(&mantissa, &exponent, s[j] - '0', 1);
            j++;
        }
    }
    if (j < len && (s[j] == 'e' || s[j] == 'E')) {
        int k = j + 1;
        int sign = 1;
        if (k < len && (s[k] == '+' || s[k] == '-')) {
            sign = s[k] == '-' ? -1 : 1;
            k++;
        }
        if (k < len && char_is_digit(s[k])) {
            int e = 0;
            while (k < len && char_is_digit(s[k])) {
                if (e < 10000) e = e * 10 + (s[k] - '0');
                k++;
            }
            exponent += sign * e;
            plain = 0;
            j = k;
        }
    }
    t->kind = T_NUM;
    t->number = compose(mantissa, exponent);
    t->digits = plain ? integer_digits : 0;
    return j;
}

static int lex_date(const char *s, int i, int len, token *t)
{
    int groups[3];
    int widths[3];
    char separator = 0;
    int j = i;
    for (int g = 0; g < 3; g++) {
        int v = 0;
        int w = 0;
        while (j < len && char_is_digit(s[j]) && w < 5) {
            v = v * 10 + (s[j] - '0');
            j++;
            w++;
        }
        if (w == 0 || w > 4) return 0;
        groups[g] = v;
        widths[g] = w;
        if (g < 2) {
            if (j >= len || !(s[j] == '/' || s[j] == '-' || s[j] == '.')) return 0;
            if (g == 0) {
                separator = s[j];
            } else if (s[j] != separator) {
                return 0;
            }
            j++;
        }
    }
    if (j < len && (char_is_digit(s[j]) || char_is_letter(s[j]))) return 0;
    int64_t minutes = 0;
    int ok = 0;
    if (widths[0] == 4 && widths[1] <= 2 && widths[2] <= 2) {
        ok = date_from_parts(groups[0], groups[1], groups[2], separator != '-', &minutes);
    } else if (widths[0] <= 2 && widths[1] <= 2 && widths[2] == 4) {
        ok = date_from_numeric(groups[0], groups[1], groups[2], &minutes);
    }
    if (!ok) return 0;
    t->kind = T_DATE;
    t->minutes = minutes;
    return j;
}

static int lex_identifier(const char *s, int i, int len)
{
    int start = i;
    while (i < len) {
        unsigned char c = (unsigned char)s[i];
        if (char_is_letter((char)c) || char_is_digit((char)c) || c == '_') {
            i++;
            continue;
        }
        if (c >= 0x80) {
            int width, op;
            const char *code;
            if (match_special(s, i, len, &width, &op, &code) != SPECIAL_NONE) break;
            int w = utf8_width(c);
            i = i + w > len ? len : i + w;
            continue;
        }
        break;
    }
    if (i + 1 < len && s[i] == '/' && char_is_letter(s[i + 1])) {
        int j = i + 1;
        while (j < len && char_is_letter(s[j])) j++;
        if (unit_find(s + start, j - start) >= 0) i = j;
    }
    return i;
}

static int lex_ascii_operator(const char *s, int i, int len, token *t)
{
    char c = s[i];
    switch (c) {
    case '+':
    case '-':
    case '/':
    case '^':
        t->kind = T_OP;
        t->op = c;
        return i + 1;
    case '*':
        t->kind = T_OP;
        if (i + 1 < len && s[i + 1] == '*') {
            t->op = '^';
            return i + 2;
        }
        t->op = '*';
        return i + 1;
    case '(':
        t->kind = T_LPAREN;
        return i + 1;
    case ')':
        t->kind = T_RPAREN;
        return i + 1;
    case ',':
        t->kind = T_COMMA;
        return i + 1;
    case '!':
        t->kind = T_BANG;
        return i + 1;
    case '=':
        t->kind = T_EQUALS;
        return i + 1;
    case '%':
        t->kind = T_PERCENT;
        return i + 1;
    default:
        return -1;
    }
}

int lex_line(const char *s, int len, token **out, unsigned *symbol_mask)
{
    token *tokens = arena_alloc(sizeof(token) * (size_t)(len + 1));
    if (!tokens) return -1;
    int count = 0;
    int i = 0;
    while (i < len) {
        char c = s[i];
        if (c == ' ' || c == '\t' || c == '\r') {
            i++;
            continue;
        }
        token *t = &tokens[count];
        memset(t, 0, sizeof *t);
        t->text = s + i;
        int width = 0;
        int op = 0;
        const char *code = 0;
        int special = (unsigned char)c >= 0x80 ? match_special(s, i, len, &width, &op, &code) : SPECIAL_NONE;
        if (special == SPECIAL_SPACE) {
            i += width;
            continue;
        }
        if (char_is_digit(c) || (c == '.' && i + 1 < len && char_is_digit(s[i + 1]))) {
            int next = char_is_digit(c) ? lex_date(s, i, len, t) : 0;
            i = next ? next : lex_number(s, i, len, t);
        } else if (c == '$' || special == SPECIAL_CURRENCY) {
            t->kind = T_CURRENCY;
            t->currency = currency_find(c == '$' ? "USD" : code, 3);
            if (t->currency < 0) return -1;
            *symbol_mask |= currency_symbol_bit(t->currency);
            i += c == '$' ? 1 : width;
        } else if (special == SPECIAL_ELLIPSIS || (c == '.' && i + 2 < len && s[i + 1] == '.' && s[i + 2] == '.')) {
            t->kind = T_ELLIPSIS;
            i += special == SPECIAL_ELLIPSIS ? width : 3;
        } else if (special == SPECIAL_OPERATOR) {
            t->kind = T_OP;
            t->op = op;
            i += width;
        } else if (special == SPECIAL_PI) {
            t->kind = T_IDENT;
            i += width;
        } else if (special == SPECIAL_DEGREE) {
            t->kind = T_IDENT;
            i += width;
            while (i < len && char_is_letter(s[i])) i++;
        } else if (char_is_letter(c) || c == '_' || (unsigned char)c >= 0x80) {
            t->kind = T_IDENT;
            i = lex_identifier(s, i, len);
        } else {
            i = lex_ascii_operator(s, i, len, t);
            if (i < 0) return -1;
        }
        t->len = (int)(s + i - t->text);
        count++;
    }
    tokens[count].kind = T_END;
    *out = tokens;
    return count;
}
