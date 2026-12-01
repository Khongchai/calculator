#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"

calc_context ctx;

char *calc_alloc(size_t n) { return malloc(n ? n : 1); }

void calc_free(char *p) { free(p); }

const binding *context_lookup(const char *s, int len)
{
    for (int i = ctx.local_count - 1; i >= 0; i--) {
        if (ctx.locals[i].len == len && memcmp(ctx.locals[i].name, s, (size_t)len) == 0) return &ctx.locals[i];
    }
    for (int i = ctx.variable_count - 1; i >= 0; i--) {
        if (ctx.variables[i].len == len && memcmp(ctx.variables[i].name, s, (size_t)len) == 0) return &ctx.variables[i];
    }
    return NULL;
}

static void assign_variable(const char *name, int len, value v)
{
    if (word_equals(name, len, "em") || word_equals(name, len, "rem")) {
        if (v.kind == V_UNIT && unit_category(v.unit) == CAT_LENGTH) {
            units_set_css(word_equals(name, len, "em") ? TAG_EM : TAG_REM,
                          unit_to_base(v.unit, v.amount) / unit_pixel_meters());
        }
        return;
    }
    for (int i = 0; i < ctx.variable_count; i++) {
        if (ctx.variables[i].len == len && memcmp(ctx.variables[i].name, name, (size_t)len) == 0) {
            ctx.variables[i].v = v;
            return;
        }
    }
    if (ctx.variable_count == ctx.variable_capacity) {
        int capacity = ctx.variable_capacity ? ctx.variable_capacity * 2 : 16;
        binding *grown = arena_alloc(sizeof(binding) * (size_t)capacity);
        if (!grown) return;
        if (ctx.variable_count) memcpy(grown, ctx.variables, sizeof(binding) * (size_t)ctx.variable_count);
        ctx.variables = grown;
        ctx.variable_capacity = capacity;
    }
    binding *b = &ctx.variables[ctx.variable_count++];
    b->name = name;
    b->len = len;
    b->v = v;
}

static int is_blank(char c) { return c == ' ' || c == '\t' || c == '\r'; }

static int strip_comment_and_label(const char *s, int len, int *begin)
{
    int end = len;
    for (int i = 0; i < len; i++) {
        if (s[i] == '#' || (s[i] == '/' && i + 1 < len && s[i + 1] == '/')) {
            end = i;
            break;
        }
    }
    *begin = 0;
    for (int i = 0; i < end; i++) {
        if (s[i] == ':') {
            int between_digits = i > 0 && char_is_digit(s[i - 1]) && i + 1 < end && char_is_digit(s[i + 1]);
            if (!between_digits) *begin = i + 1;
            break;
        }
    }
    return end;
}

static void process_line(const char *s, int len, int index, unsigned *symbol_mask)
{
    line_info *line = &ctx.lines[index];
    int blank = 1;
    for (int i = 0; i < len && blank; i++) {
        if (!is_blank(s[i])) blank = 0;
    }
    if (blank) {
        line->blank = 1;
        return;
    }
    int begin;
    int end = strip_comment_and_label(s, len, &begin);
    token *tokens;
    int count = lex_line(s + begin, end - begin, &tokens, symbol_mask);
    if (count <= 0) return;
    if (tokens[count - 1].kind == T_EQUALS) count--;
    int equals = -1;
    for (int i = 0; i < count; i++) {
        if (tokens[i].kind == T_EQUALS) {
            equals = i;
            break;
        }
    }
    int assignment = 0;
    const token *expression = tokens;
    int expression_count = count;
    if (equals >= 0) {
        if (equals == 1 && tokens[0].kind == T_IDENT && equals + 1 < count &&
            !is_reserved_name(tokens[0].text, tokens[0].len)) {
            assignment = 1;
            expression = tokens + 2;
            expression_count = count - 2;
            for (int i = 0; i < expression_count; i++) {
                if (expression[i].kind == T_EQUALS) {
                    expression_count = i;
                    break;
                }
            }
        } else {
            expression_count = equals;
        }
    }
    if (expression_count <= 0) return;
    node *n = parse_tokens(expression, expression_count, !assignment);
    if (!n) return;
    ctx.line_index = index;
    ctx.used_aggregate = 0;
    value v;
    if (!eval_node(n, &v)) return;
    line->has_value = 1;
    line->v = v;
    line->excluded = assignment || ctx.used_aggregate;
    if (assignment) assign_variable(tokens[0].text, tokens[0].len, v);
}

static int ends_with_equals(const char *s, int len)
{
    while (len > 0 && is_blank(s[len - 1])) len--;
    return len > 0 && s[len - 1] == '=';
}

const char *calc_eval(const char *text, size_t len, int target_line, double now_ms, int utc_offset_min)
{
    static char result[256];
    arena_reset();
    units_reset_css();
    memset(&ctx, 0, sizeof ctx);
    if (!text || target_line < 0 || !isfinite(now_ms) || len > 0x7fffffff) return NULL;
    int line_count = 1;
    for (size_t i = 0; i < len; i++) {
        if (text[i] == '\n') line_count++;
    }
    if (target_line >= line_count) return NULL;
    ctx.now = (int64_t)floor(now_ms / 60000.0) + utc_offset_min;
    ctx.today = floor_div(ctx.now, 1440) * 1440;
    ctx.lines = arena_alloc(sizeof(line_info) * (size_t)(target_line + 1));
    if (!ctx.lines) return NULL;
    size_t pos = 0;
    for (int line = 0; line <= target_line; line++) {
        size_t end = pos;
        while (end < len && text[end] != '\n') end++;
        int line_len = (int)(end - pos);
        unsigned symbol_mask = 0;
        if (line == target_line) {
            if (!ends_with_equals(text + pos, line_len)) return NULL;
            process_line(text + pos, line_len, line, &symbol_mask);
            if (!ctx.lines[line].has_value) return NULL;
            if (!format_value(result, (int)sizeof result, &ctx.lines[line].v, symbol_mask)) return NULL;
            return result;
        }
        process_line(text + pos, line_len, line, &symbol_mask);
        pos = end + 1;
    }
    return NULL;
}
