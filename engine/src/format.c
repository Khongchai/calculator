#include <math.h>
#include <string.h>

#include "engine.h"

static double scale10(double x, int p)
{
    if (p >= 0) {
        while (p > 22) {
            x *= 1e22;
            p -= 22;
        }
        return x * pow10_exact(p);
    }
    while (p < -22) {
        x /= 1e22;
        p += 22;
    }
    return x / pow10_exact(-p);
}

static void decompose(double x, int64_t *mantissa, int *exponent)
{
    int k = (int)floor(log10(x));
    double r = floor(scale10(x, 9 - k) + 0.5);
    if (r >= 1e10) {
        k++;
        r = floor(scale10(x, 9 - k) + 0.5);
    } else if (r < 1e9) {
        k--;
        r = floor(scale10(x, 9 - k) + 0.5);
    }
    if (r >= 1e10) {
        r = 1e9;
        k++;
    }
    *mantissa = (int64_t)r;
    *exponent = k - 9;
}

static int digit_string(int64_t m, char *out)
{
    char reversed[24];
    int n = 0;
    do {
        reversed[n++] = (char)('0' + m % 10);
        m /= 10;
    } while (m);
    for (int i = 0; i < n; i++) out[i] = reversed[n - 1 - i];
    out[n] = 0;
    return n;
}

static void strip_zeros(int64_t *m, int *e)
{
    while (*m != 0 && *m % 10 == 0) {
        *m /= 10;
        (*e)++;
    }
}

static void round_to_decimals(int64_t *m, int *e, int decimals)
{
    if (*e >= -decimals) return;
    int k = -decimals - *e;
    if (k > 10) {
        *m = 0;
    } else {
        int64_t p = (int64_t)pow10_exact(k);
        *m = (*m + p / 2) / p;
    }
    *e = -decimals;
}

static void append_fixed(text_buffer *t, int64_t m, int e, int min_fraction)
{
    char digits[24];
    int n = digit_string(m, digits);
    char integer[64];
    char fraction[64];
    int integer_len = 0;
    int fraction_len = 0;
    if (e >= 0) {
        for (int i = 0; i < n; i++) integer[integer_len++] = digits[i];
        for (int i = 0; i < e && integer_len < 40; i++) integer[integer_len++] = '0';
    } else {
        int f = -e;
        if (n > f) {
            for (int i = 0; i < n - f; i++) integer[integer_len++] = digits[i];
            for (int i = n - f; i < n; i++) fraction[fraction_len++] = digits[i];
        } else {
            integer[integer_len++] = '0';
            for (int i = 0; i < f - n && fraction_len < 40; i++) fraction[fraction_len++] = '0';
            for (int i = 0; i < n; i++) fraction[fraction_len++] = digits[i];
        }
    }
    for (int i = 0; i < integer_len; i++) {
        if (i > 0 && (integer_len - i) % 3 == 0) text_append_n(t, ",", 1);
        text_append_n(t, &integer[i], 1);
    }
    if (fraction_len == 0) return;
    while (fraction_len < min_fraction) fraction[fraction_len++] = '0';
    text_append_n(t, ".", 1);
    text_append_n(t, fraction, fraction_len);
}

static void append_scientific(text_buffer *t, int64_t m, int e)
{
    char digits[24];
    int n = digit_string(m, digits);
    text_append_n(t, digits, 1);
    if (n > 1) {
        text_append_n(t, ".", 1);
        text_append_n(t, digits + 1, n - 1);
    }
    text_append_n(t, "e", 1);
    text_append_int(t, e + n - 1, 1);
}

static void append_number(text_buffer *t, double x, int decimals, int pad)
{
    if (x == 0) {
        text_append(t, "0");
        return;
    }
    int64_t m;
    int e;
    char digits[24];
    decompose(fabs(x), &m, &e);
    int magnitude = e + digit_string(m, digits) - 1;
    if (decimals >= 0 && magnitude < 15) {
        round_to_decimals(&m, &e, decimals);
        strip_zeros(&m, &e);
        if (m == 0) {
            text_append(t, "0");
            return;
        }
        if (x < 0) text_append(t, "-");
        append_fixed(t, m, e, pad ? 2 : 0);
        return;
    }
    strip_zeros(&m, &e);
    if (x < 0) text_append(t, "-");
    if (magnitude >= 15 || magnitude < -6) {
        append_scientific(t, m, e);
    } else {
        append_fixed(t, m, e, 0);
    }
}

static void append_hours_minutes(text_buffer *t, double amount)
{
    double total = floor(fabs(amount) + 0.5);
    if (total > 1e15) {
        append_number(t, amount, 2, 0);
        text_append(t, " min");
        return;
    }
    int64_t minutes = (int64_t)total;
    int64_t hours = minutes / 60;
    int64_t rest = minutes % 60;
    if (amount < 0 && minutes) text_append(t, "-");
    if (hours) {
        text_append_int(t, hours, 1);
        text_append(t, " h");
    }
    if (rest || !hours) {
        if (hours) text_append(t, " ");
        text_append_int(t, rest, 1);
        text_append(t, " min");
    }
}

static void append_unit(text_buffer *t, const value *v)
{
    if (unit_tag(v->unit) == TAG_HOURS_MINUTES) {
        append_hours_minutes(t, v->amount);
        return;
    }
    char number[96];
    text_buffer n = {number, 0, sizeof number, 0};
    number[0] = 0;
    int small = v->amount != 0 && fabs(v->amount) < 0.01;
    append_number(&n, v->amount, small ? -1 : 2, 0);
    int singular = strcmp(number, "1") == 0 || strcmp(number, "-1") == 0;
    text_append(t, number);
    text_append(t, " ");
    text_append(t, unit_display(v->unit, !singular));
}

static void append_currency(text_buffer *t, const value *v, unsigned symbol_mask)
{
    double magnitude = fabs(v->amount);
    char number[96];
    text_buffer n = {number, 0, sizeof number, 0};
    number[0] = 0;
    if (currency_is_precise(v->unit)) {
        append_number(&n, magnitude, magnitude < 1e-8 ? -1 : 8, 0);
    } else if (magnitude < 0.01) {
        append_number(&n, magnitude, 8, 0);
        if (magnitude != 0 && strcmp(number, "0") == 0) {
            n.len = 0;
            append_number(&n, magnitude, -1, 0);
        }
    } else {
        append_number(&n, magnitude, 2, 1);
    }
    int zero = strcmp(number, "0") == 0;
    const char *symbol = currency_symbol(v->unit);
    if (v->amount < 0 && !zero) text_append(t, "-");
    if (symbol && (symbol_mask & currency_symbol_bit(v->unit))) {
        text_append(t, symbol);
        text_append(t, number);
    } else {
        text_append(t, number);
        text_append(t, " ");
        text_append(t, currency_code(v->unit));
    }
}

int format_value(char *out, int cap, const value *v, unsigned symbol_mask)
{
    text_buffer t = {out, 0, cap, 0};
    if (cap <= 0) return 0;
    out[0] = 0;
    switch (v->kind) {
    case V_NUM:
        append_number(&t, v->amount, -1, 0);
        break;
    case V_PCT:
        append_number(&t, v->amount * 100, -1, 0);
        text_append(&t, "%");
        break;
    case V_UNIT:
        append_unit(&t, v);
        break;
    case V_CUR:
        append_currency(&t, v, symbol_mask);
        break;
    case V_DATE:
        date_format(&t, v->minutes, v->has_time);
        break;
    default:
        return 0;
    }
    return !t.overflow;
}
