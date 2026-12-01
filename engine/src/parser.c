#include <math.h>
#include <string.h>

#include "engine.h"

typedef struct {
    token *tokens;
    int pos;
    const char *locals[8];
    int local_lens[8];
    int local_count;
    int depth;
} parser;

static token *peek_at(parser *p, int offset)
{
    int i = p->pos;
    while (offset > 0 && p->tokens[i].kind != T_END) {
        i++;
        offset--;
    }
    return &p->tokens[i];
}

static token *peek(parser *p) { return &p->tokens[p->pos]; }

static void advance(parser *p, int count)
{
    while (count-- > 0 && p->tokens[p->pos].kind != T_END) p->pos++;
}

static int is_word(const token *t, const char *word) { return t->kind == T_IDENT && word_equals(t->text, t->len, word); }

static int is_op(const token *t, int op) { return t->kind == T_OP && t->op == op; }

static int in_word_list(const token *t, const char *const *words)
{
    for (int i = 0; words[i]; i++) {
        if (is_word(t, words[i])) return 1;
    }
    return 0;
}

static int date_keyword(const token *t)
{
    static const char *const words[] = {"today", "now", "tomorrow", "yesterday"};
    for (int i = 0; i < 4; i++) {
        if (is_word(t, words[i])) return i;
    }
    return -1;
}

static int aggregate_keyword(const token *t)
{
    if (is_word(t, "sum") || is_word(t, "total")) return 0;
    if (is_word(t, "average") || is_word(t, "avg")) return 1;
    return -1;
}

static int previous_keyword(const token *t) { return is_word(t, "prev") || is_word(t, "ans"); }

static int is_operator_word(const token *t)
{
    static const char *const words[] = {"plus", "minus", "times", "multiplied", "divided", "by", "mod", "of",
                                        "off", "on", "in", "to", "as", "into", "from", "ago", "a", "an",
                                        "sq", "square", "next", "last", 0};
    return in_word_list(t, words);
}

static int function_find(const token *t)
{
    static const struct {
        const char *name;
        int id;
    } functions[] = {
        {"sqrt", F_SQRT},   {"cbrt", F_CBRT},   {"abs", F_ABS},         {"round", F_ROUND},     {"floor", F_FLOOR},
        {"ceil", F_CEIL},   {"ln", F_LN},       {"log", F_LOG},         {"log2", F_LOG2},       {"log10", F_LOG10},
        {"exp", F_EXP},     {"sin", F_SIN},     {"cos", F_COS},         {"tan", F_TAN},         {"asin", F_ASIN},
        {"acos", F_ACOS},   {"atan", F_ATAN},   {"sinh", F_SINH},       {"cosh", F_COSH},       {"tanh", F_TANH},
        {"min", F_MIN},     {"max", F_MAX},     {"fact", F_FACT},       {"factorial", F_FACT},  {"geo", F_GEO},
        {"arith", F_ARITH}, {"sum", F_SUM},     {"total", F_SUM},       {"prod", F_PROD},       {"product", F_PROD},
        {"average", F_AVERAGE}, {"avg", F_AVERAGE}, {"mean", F_AVERAGE},
    };
    if (t->kind != T_IDENT) return -1;
    for (size_t i = 0; i < sizeof functions / sizeof functions[0]; i++) {
        if (word_equals(t->text, t->len, functions[i].name)) return functions[i].id;
    }
    return -1;
}

static int constant_find(const token *t, double *out)
{
    static const struct {
        const char *name;
        double v;
    } constants[] = {
        {"pi", 3.14159265358979323846},  {"\xCF\x80", 3.14159265358979323846}, {"e", 2.71828182845904523536},
        {"tau", 6.28318530717958647692}, {"phi", 1.61803398874989484820},      {"inf", INFINITY},
        {"infinity", INFINITY},
    };
    if (t->kind != T_IDENT) return 0;
    for (size_t i = 0; i < sizeof constants / sizeof constants[0]; i++) {
        if (word_equals(t->text, t->len, constants[i].name)) {
            *out = constants[i].v;
            return 1;
        }
    }
    return 0;
}

int is_reserved_name(const char *s, int len)
{
    token t;
    memset(&t, 0, sizeof t);
    t.kind = T_IDENT;
    t.text = s;
    t.len = len;
    static const char *const words[] = {"plus", "minus", "times", "mod", "of", "off", "on", "in",
                                        "to", "as", "into", "from", "ago", "by", 0};
    return date_keyword(&t) >= 0 || aggregate_keyword(&t) >= 0 || previous_keyword(&t) || in_word_list(&t, words);
}

static int is_variable(parser *p, const token *t)
{
    if (t->kind != T_IDENT) return 0;
    for (int i = 0; i < p->local_count; i++) {
        if (p->local_lens[i] == t->len && memcmp(p->locals[i], t->text, (size_t)t->len) == 0) return 1;
    }
    return context_lookup(t->text, t->len) != NULL;
}

static int is_day_number(const token *t) { return t->kind == T_NUM && t->digits >= 1 && t->digits <= 2 && t->number >= 1 && t->number <= 31; }

static int is_year_number(const token *t) { return t->kind == T_NUM && t->digits == 4; }

static int is_known_word(parser *p, const token *t)
{
    double ignored;
    return is_variable(p, t) || is_operator_word(t) || date_keyword(t) >= 0 || aggregate_keyword(t) >= 0 ||
           previous_keyword(t) || function_find(t) >= 0 || constant_find(t, &ignored) ||
           unit_find(t->text, t->len) >= 0 || currency_find(t->text, t->len) >= 0 ||
           date_month_from_name(t->text, t->len) || date_weekday_from_name(t->text, t->len) >= 0;
}

static node *make(int kind)
{
    node *n = arena_alloc(sizeof *n);
    if (n) n->kind = kind;
    return n;
}

static node *make_literal(value v)
{
    node *n = make(N_LITERAL);
    if (n) n->literal = v;
    return n;
}

static node *make_date(int64_t minutes)
{
    value v;
    memset(&v, 0, sizeof v);
    v.kind = V_DATE;
    v.minutes = minutes;
    return make_literal(v);
}

static node *wrap(int kind, int op, node *a, node *b)
{
    if (!a) return NULL;
    if (kind == N_BINARY || kind == N_FROM || kind == N_AS_PERCENT_OF) {
        if (!b) return NULL;
    }
    node *n = make(kind);
    if (!n) return NULL;
    n->op = op;
    n->a = a;
    n->b = b;
    return n;
}

static int64_t current_year(void)
{
    int64_t y;
    int m, d;
    civil_from_days(floor_div(ctx.today, 1440), &y, &m, &d);
    return y;
}

static node *parse_conversion(parser *p);
static node *parse_unary(parser *p);
static node *parse_power(parser *p);

static int parse_unit_word(parser *p, int *kind, int *id)
{
    token *t = peek(p);
    if (t->kind != T_IDENT) return 0;
    if ((is_word(t, "sq") || is_word(t, "square")) && peek_at(p, 1)->kind == T_IDENT) {
        token *next = peek_at(p, 1);
        int area = unit_find_area(unit_find(next->text, next->len));
        if (area < 0) return 0;
        advance(p, 2);
        *kind = TARGET_UNIT;
        *id = area;
        return 1;
    }
    int unit = unit_find(t->text, t->len);
    if (unit >= 0 && unit_tag(unit) != TAG_HOURS_MINUTES) {
        advance(p, 1);
        *kind = TARGET_UNIT;
        *id = unit;
        return 1;
    }
    int currency = currency_find(t->text, t->len);
    if (currency >= 0) {
        advance(p, 1);
        *kind = TARGET_CURRENCY;
        *id = currency;
        return 1;
    }
    return 0;
}

static int parse_target(parser *p, int *kind, int *id)
{
    token *t = peek(p);
    if (t->kind == T_PERCENT) {
        advance(p, 1);
        *kind = TARGET_PERCENT;
        *id = 0;
        return 1;
    }
    if (t->kind == T_CURRENCY) {
        advance(p, 1);
        *kind = TARGET_CURRENCY;
        *id = t->currency;
        return 1;
    }
    return parse_unit_word(p, kind, id);
}

static int target_follows(parser *p, int offset)
{
    token *t = peek_at(p, offset);
    if (t->kind == T_PERCENT || t->kind == T_CURRENCY) return 1;
    if (t->kind != T_IDENT || is_word(t, "in") || is_word(t, "to")) return 0;
    if (is_word(t, "sq") || is_word(t, "square")) return 1;
    return unit_find(t->text, t->len) >= 0 || currency_find(t->text, t->len) >= 0;
}

static int starts_primary(parser *p)
{
    token *t = peek(p);
    switch (t->kind) {
    case T_NUM:
    case T_DATE:
    case T_LPAREN:
        return 1;
    case T_CURRENCY:
        return peek_at(p, 1)->kind == T_NUM;
    case T_IDENT: {
        double ignored;
        token *next = peek_at(p, 1);
        if (is_variable(p, t) || date_keyword(t) >= 0 || previous_keyword(t) || constant_find(t, &ignored)) return 1;
        if ((is_word(t, "next") || is_word(t, "last")) && date_weekday_from_name(next->text, next->len) >= 0) return 1;
        if (aggregate_keyword(t) >= 0) return 1;
        if (function_find(t) >= 0 && next->kind == T_LPAREN) return 1;
        return date_month_from_name(t->text, t->len) && is_day_number(next);
    }
    default:
        return 0;
    }
}

static node *parse_args(parser *p, node *call)
{
    node *args[16];
    int count = 0;
    if (peek(p)->kind == T_RPAREN) {
        advance(p, 1);
    } else {
        for (;;) {
            node *arg = parse_conversion(p);
            if (!arg || count >= 16) return NULL;
            args[count++] = arg;
            if (peek(p)->kind == T_COMMA) {
                advance(p, 1);
                continue;
            }
            if (peek(p)->kind != T_RPAREN) return NULL;
            advance(p, 1);
            break;
        }
    }
    call->args = arena_alloc(sizeof(node *) * (size_t)(count ? count : 1));
    if (!call->args) return NULL;
    memcpy(call->args, args, sizeof(node *) * (size_t)count);
    call->arg_count = count;
    return call;
}

static node *parse_series(parser *p, int function)
{
    token *variable = peek(p);
    if (p->local_count >= 8) return NULL;
    advance(p, 2);
    p->locals[p->local_count] = variable->text;
    p->local_lens[p->local_count] = variable->len;
    p->local_count++;
    node *from = parse_conversion(p);
    node *to = NULL;
    node *body = NULL;
    if (from && peek(p)->kind == T_COMMA) {
        advance(p, 1);
        to = parse_conversion(p);
    }
    if (to && peek(p)->kind == T_COMMA) {
        advance(p, 1);
        body = parse_conversion(p);
    }
    p->local_count--;
    if (!body || peek(p)->kind != T_RPAREN) return NULL;
    advance(p, 1);
    node *n = make(N_SERIES);
    if (!n) return NULL;
    n->op = function;
    n->name = variable->text;
    n->name_len = variable->len;
    n->a = from;
    n->b = to;
    n->c = body;
    return n;
}

static node *parse_call(parser *p, int function)
{
    advance(p, 1);
    node *call = make(N_CALL);
    if (!call) return NULL;
    call->op = function;
    if (peek(p)->kind != T_LPAREN) {
        node *arg = parse_unary(p);
        if (!arg) return NULL;
        call->args = arena_alloc(sizeof(node *));
        if (!call->args) return NULL;
        call->args[0] = arg;
        call->arg_count = 1;
        return call;
    }
    advance(p, 1);
    if ((function == F_SUM || function == F_PROD) && peek(p)->kind == T_IDENT && peek_at(p, 1)->kind == T_COMMA) {
        int saved = p->pos;
        node *series = parse_series(p, function);
        if (series) return series;
        p->pos = saved;
    }
    return parse_args(p, call);
}

static node *parse_month_first_date(parser *p, int month)
{
    int day = (int)peek_at(p, 1)->number;
    advance(p, 2);
    int64_t year = current_year();
    if (peek(p)->kind == T_COMMA && is_year_number(peek_at(p, 1))) advance(p, 1);
    if (is_year_number(peek(p))) {
        year = (int64_t)peek(p)->number;
        advance(p, 1);
    }
    int64_t minutes;
    if (!date_from_parts(year, month, day, 1, &minutes)) return NULL;
    return make_date(minutes);
}

static node *parse_word_primary(parser *p)
{
    token *t = peek(p);
    token *next = peek_at(p, 1);
    int month = date_month_from_name(t->text, t->len);
    if (month && is_day_number(next)) return parse_month_first_date(p, month);
    if (is_variable(p, t)) {
        node *n = make(N_VARIABLE);
        if (!n) return NULL;
        n->name = t->text;
        n->name_len = t->len;
        advance(p, 1);
        return n;
    }
    int keyword = date_keyword(t);
    if (keyword >= 0) {
        advance(p, 1);
        node *n = make(N_DATE_KEYWORD);
        if (n) n->op = keyword;
        return n;
    }
    if (is_word(t, "next") || is_word(t, "last")) {
        int weekday = date_weekday_from_name(next->text, next->len);
        if (weekday < 0) return NULL;
        node *n = make(N_WEEKDAY);
        if (!n) return NULL;
        n->op = weekday;
        n->direction = is_word(t, "next") ? 1 : -1;
        advance(p, 2);
        return n;
    }
    int aggregate = aggregate_keyword(t);
    if (aggregate >= 0 && next->kind != T_LPAREN) {
        advance(p, 1);
        node *n = make(N_AGGREGATE);
        if (n) n->op = aggregate;
        return n;
    }
    if (previous_keyword(t)) {
        advance(p, 1);
        return make(N_PREVIOUS);
    }
    int function = function_find(t);
    if (function >= 0) return parse_call(p, function);
    double constant;
    if (constant_find(t, &constant)) {
        advance(p, 1);
        return make_literal(value_number(constant));
    }
    return NULL;
}

static node *parse_number_primary(parser *p)
{
    token *t = peek(p);
    advance(p, 1);
    token *m = peek(p);
    int month = m->kind == T_IDENT ? date_month_from_name(m->text, m->len) : 0;
    if (month && is_day_number(t)) {
        advance(p, 1);
        int64_t year = current_year();
        if (is_year_number(peek(p))) {
            year = (int64_t)peek(p)->number;
            advance(p, 1);
        }
        int64_t minutes;
        if (!date_from_parts(year, month, (int)t->number, 1, &minutes)) return NULL;
        return make_date(minutes);
    }
    return make_literal(value_number(t->number));
}

static node *parse_primary(parser *p)
{
    token *t = peek(p);
    switch (t->kind) {
    case T_NUM:
        return parse_number_primary(p);
    case T_DATE:
        advance(p, 1);
        return make_date(t->minutes);
    case T_CURRENCY: {
        token *number = peek_at(p, 1);
        if (number->kind != T_NUM) return NULL;
        advance(p, 2);
        value v = value_number(number->number);
        v.kind = V_CUR;
        v.unit = t->currency;
        return make_literal(v);
    }
    case T_LPAREN: {
        advance(p, 1);
        node *n = parse_conversion(p);
        if (!n || peek(p)->kind != T_RPAREN) return NULL;
        advance(p, 1);
        return n;
    }
    case T_IDENT:
        return parse_word_primary(p);
    default:
        return NULL;
    }
}

static node *attach(node *n, int kind, int id)
{
    node *a = wrap(N_ATTACH, 0, n, NULL);
    if (!a) return NULL;
    a->target_kind = kind;
    a->target_id = id;
    return a;
}

static node *parse_postfix(parser *p)
{
    node *n = parse_primary(p);
    if (!n) return NULL;
    int has_unit = n->kind == N_LITERAL && n->literal.kind != V_NUM;
    for (;;) {
        token *t = peek(p);
        if (t->kind == T_BANG) {
            advance(p, 1);
            n = wrap(N_FACTORIAL, 0, n, NULL);
            if (!n) return NULL;
            continue;
        }
        if (t->kind == T_PERCENT) {
            if (has_unit) break;
            advance(p, 1);
            n = wrap(N_PERCENT, 0, n, NULL);
            if (!n) return NULL;
            has_unit = 1;
            continue;
        }
        if (has_unit) break;
        if (t->kind == T_CURRENCY && peek_at(p, 1)->kind != T_NUM) {
            advance(p, 1);
            n = attach(n, TARGET_CURRENCY, t->currency);
            if (!n) return NULL;
            has_unit = 1;
            continue;
        }
        if (t->kind != T_IDENT || is_variable(p, t)) break;
        if (is_word(t, "in") && target_follows(p, 1)) break;
        int kind, id;
        if (!parse_unit_word(p, &kind, &id)) break;
        n = attach(n, kind, id);
        if (!n) return NULL;
        has_unit = 1;
    }
    return n;
}

static node *parse_power(parser *p)
{
    node *base = parse_postfix(p);
    if (!base) return NULL;
    if (is_op(peek(p), '^')) {
        advance(p, 1);
        return wrap(N_BINARY, '^', base, parse_unary(p));
    }
    return base;
}

static node *parse_signed(parser *p)
{
    if (is_op(peek(p), '-')) {
        advance(p, 1);
        return wrap(N_NEGATE, 0, parse_unary(p), NULL);
    }
    if (is_op(peek(p), '+')) {
        advance(p, 1);
        return parse_unary(p);
    }
    return parse_power(p);
}

static node *parse_unary(parser *p)
{
    if (p->depth >= 200) return NULL;
    p->depth++;
    node *n = parse_signed(p);
    p->depth--;
    return n;
}

static node *parse_multiplicative(parser *p)
{
    node *n = parse_unary(p);
    while (n) {
        token *t = peek(p);
        int op = 0;
        int implicit = 0;
        if (is_op(t, '*') || is_op(t, '/')) {
            op = t->op;
            advance(p, 1);
        } else if (is_word(t, "times")) {
            op = '*';
            advance(p, 1);
        } else if (is_word(t, "multiplied") && is_word(peek_at(p, 1), "by")) {
            op = '*';
            advance(p, 2);
        } else if (is_word(t, "divided") && is_word(peek_at(p, 1), "by")) {
            op = '/';
            advance(p, 2);
        } else if (is_word(t, "mod")) {
            op = 'm';
            advance(p, 1);
        } else if (is_word(t, "of")) {
            op = 'o';
            advance(p, 1);
        } else if (is_word(t, "off")) {
            op = 'f';
            advance(p, 1);
        } else if (is_word(t, "on")) {
            op = 'n';
            advance(p, 1);
        } else if (starts_primary(p)) {
            op = '*';
            implicit = 1;
        } else {
            break;
        }
        n = wrap(N_BINARY, op, n, implicit ? parse_power(p) : parse_unary(p));
    }
    return n;
}

static node *parse_progression(parser *p, node **terms, int count)
{
    advance(p, peek(p)->kind == T_ELLIPSIS ? 1 : 2);
    node *n = make(N_PROGRESSION);
    if (!n) return NULL;
    if (is_op(peek(p), '+') || is_word(peek(p), "plus")) {
        advance(p, 1);
        n->c = parse_multiplicative(p);
        if (!n->c) return NULL;
    }
    n->args = arena_alloc(sizeof(node *) * (size_t)count);
    if (!n->args) return NULL;
    memcpy(n->args, terms, sizeof(node *) * (size_t)count);
    n->arg_count = count;
    return n;
}

static node *parse_additive(parser *p)
{
    node *n = parse_multiplicative(p);
    node *terms[16] = {n};
    int term_count = 1;
    while (n) {
        token *t = peek(p);
        if (t->kind == T_ELLIPSIS || ((is_op(t, '+') || is_word(t, "plus")) && peek_at(p, 1)->kind == T_ELLIPSIS)) {
            if (term_count < 2) return NULL;
            n = parse_progression(p, terms, term_count);
            term_count = 0;
        } else if (is_op(t, '+') || is_word(t, "plus")) {
            advance(p, 1);
            node *term = parse_multiplicative(p);
            if (term_count > 0 && term_count < 16) {
                terms[term_count++] = term;
            } else {
                term_count = 0;
            }
            n = wrap(N_BINARY, '+', n, term);
        } else if (is_op(t, '-') || is_word(t, "minus")) {
            advance(p, 1);
            term_count = 0;
            n = wrap(N_BINARY, '-', n, parse_multiplicative(p));
        } else if (is_word(t, "from")) {
            advance(p, 1);
            term_count = 0;
            n = wrap(N_FROM, 0, n, parse_multiplicative(p));
        } else if (is_word(t, "ago")) {
            advance(p, 1);
            term_count = 0;
            n = wrap(N_AGO, 0, n, NULL);
        } else {
            break;
        }
    }
    return n;
}

static node *parse_conversion(parser *p)
{
    node *n = parse_additive(p);
    while (n) {
        token *t = peek(p);
        if (!(is_word(t, "in") || is_word(t, "to") || is_word(t, "as") || is_word(t, "into"))) break;
        int is_as = is_word(t, "as");
        advance(p, 1);
        if (is_as) {
            int skip = is_word(peek(p), "a") || is_word(peek(p), "an") ? 1 : 0;
            if (peek_at(p, skip)->kind == T_PERCENT && is_word(peek_at(p, skip + 1), "of")) {
                advance(p, skip + 2);
                n = wrap(N_AS_PERCENT_OF, 0, n, parse_additive(p));
                continue;
            }
        }
        int kind, id;
        if (!parse_target(p, &kind, &id)) return NULL;
        node *c = wrap(N_CONVERT, 0, n, NULL);
        if (!c) return NULL;
        c->target_kind = kind;
        c->target_id = id;
        n = c;
    }
    return n;
}

static int label_follower(const token *t) { return t->kind == T_NUM || t->kind == T_CURRENCY || t->kind == T_IDENT; }

node *parse_tokens(const token *tokens, int count, int strip_labels)
{
    token *copy = arena_alloc(sizeof(token) * (size_t)(count + 1));
    if (!copy) return NULL;
    memcpy(copy, tokens, sizeof(token) * (size_t)count);
    copy[count].kind = T_END;
    parser p;
    memset(&p, 0, sizeof p);
    p.tokens = copy;
    if (strip_labels) {
        while (peek(&p)->kind == T_IDENT && label_follower(peek_at(&p, 1)) && !is_known_word(&p, peek(&p))) {
            advance(&p, 1);
        }
    }
    node *n = parse_conversion(&p);
    if (!n || peek(&p)->kind != T_END) return NULL;
    return n;
}
