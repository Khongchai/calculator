#include <math.h>
#include <string.h>

#include "engine.h"

typedef struct {
    char code[8];
    double rate;
} currency_def;

static currency_def currencies[400];
static int currency_count;

static void ensure_currencies(void)
{
    static const char builtin[] =
        "USD EUR GBP JPY THB CNY HKD TWD KRW SGD MYR IDR PHP VND INR PKR BDT LKR NPR MMK KHR LAK "
        "AUD NZD CAD CHF SEK NOK DKK ISK PLN CZK HUF RON BGN RUB UAH TRY ILS AED SAR QAR KWD BHD "
        "OMR JOD EGP ZAR NGN KES GHS MAD BRL MXN ARS CLP COP PEN UYU BTC ETH SOL XAU XAG";
    if (currency_count) return;
    for (const char *p = builtin; *p; p += 4) {
        memcpy(currencies[currency_count].code, p, 3);
        currencies[currency_count].code[3] = 0;
        currencies[currency_count].rate = 0;
        currency_count++;
        if (!p[3]) break;
    }
    currencies[0].rate = 1;
}

static int find_code(const char *s, int len)
{
    if (len < 2 || len > 7) return -1;
    char upper[8];
    for (int i = 0; i < len; i++) {
        char c = s[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if (!((c >= 'A' && c <= 'Z') || char_is_digit(c))) return -1;
        upper[i] = c;
    }
    upper[len] = 0;
    for (int i = 0; i < currency_count; i++) {
        if (strcmp(currencies[i].code, upper) == 0) return i;
    }
    return -1;
}

int currency_find(const char *s, int len)
{
    static const char *const names[] = {
        "dollar", "USD", "dollars", "USD", "buck", "USD", "bucks", "USD", "euro", "EUR",
        "euros", "EUR", "baht", "THB", "yen", "JPY", "yuan", "CNY", "rmb", "CNY",
        "won", "KRW", "rupee", "INR", "rupees", "INR", "franc", "CHF", "francs", "CHF",
        "sterling", "GBP", "bitcoin", "BTC", "bitcoins", "BTC", "ether", "ETH", "ethereum", "ETH",
        "solana", "SOL", "gold", "XAU", "silver", "XAG"};
    static const char *const english_words[] = {"all", "top", "try", "pen", "mad", "gel", "bob",
                                                 "mop", "cup", "sos", "cop", "dop", "lak", "bam"};
    ensure_currencies();
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i += 2) {
        if (word_equals(s, len, names[i])) return find_code(names[i + 1], 3);
    }
    int id = find_code(s, len);
    if (id < 0) return -1;
    int all_upper = 1;
    for (int i = 0; i < len; i++) {
        if (s[i] >= 'a' && s[i] <= 'z') all_upper = 0;
    }
    if (!all_upper) {
        for (size_t i = 0; i < sizeof english_words / sizeof english_words[0]; i++) {
            if (word_equals(s, len, english_words[i])) return -1;
        }
    }
    return id;
}

const char *currency_code(int id) { return currencies[id].code; }

static int symbol_index(int id)
{
    static const char *const codes[] = {"USD", "EUR", "GBP", "JPY", "THB"};
    for (int i = 0; i < 5; i++) {
        if (strcmp(currencies[id].code, codes[i]) == 0) return i;
    }
    return -1;
}

const char *currency_symbol(int id)
{
    static const char *const symbols[] = {"$", "\xE2\x82\xAC", "\xC2\xA3", "\xC2\xA5", "\xE0\xB8\xBF"};
    int i = symbol_index(id);
    return i < 0 ? NULL : symbols[i];
}

unsigned currency_symbol_bit(int id)
{
    int i = id < 0 ? -1 : symbol_index(id);
    return i < 0 ? 0u : 1u << i;
}

int currency_is_precise(int id)
{
    static const char *const codes[] = {"BTC", "ETH", "SOL", "XAU", "XAG"};
    for (int i = 0; i < 5; i++) {
        if (strcmp(currencies[id].code, codes[i]) == 0) return 1;
    }
    return 0;
}

int currency_convert(int from, int to, double amount, double *out)
{
    if (from == to) {
        *out = amount;
        return 1;
    }
    double from_rate = currencies[from].rate;
    double to_rate = currencies[to].rate;
    if (!(from_rate > 0) || !(to_rate > 0)) return 0;
    *out = amount / from_rate * to_rate;
    return 1;
}

void calc_set_rate(const char *code, double units_per_usd)
{
    if (!code) return;
    ensure_currencies();
    int len = (int)strlen(code);
    int id = find_code(code, len);
    if (id < 0) {
        if (len < 2 || len > 7 || currency_count >= (int)(sizeof currencies / sizeof currencies[0])) return;
        for (int i = 0; i < len; i++) {
            char c = code[i];
            if (c >= 'a' && c <= 'z') c = (char)(c - 32);
            if (!((c >= 'A' && c <= 'Z') || char_is_digit(c))) return;
            currencies[currency_count].code[i] = c;
        }
        currencies[currency_count].code[len] = 0;
        id = currency_count++;
    }
    currencies[id].rate = isfinite(units_per_usd) && units_per_usd > 0 ? units_per_usd : 0;
    if (id == 0) currencies[0].rate = 1;
}

void calc_clear_rates(void)
{
    ensure_currencies();
    for (int i = 0; i < currency_count; i++) currencies[i].rate = 0;
    currencies[0].rate = 1;
}
