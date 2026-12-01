#ifndef CALC_ENGINE_H
#define CALC_ENGINE_H

#include <stddef.h>
#include <stdint.h>

#include "calc.h"

enum value_kind { V_NUM, V_PCT, V_UNIT, V_CUR, V_DATE };

typedef struct {
    int kind;
    int unit;
    double amount;
    int64_t minutes;
    int has_time;
} value;

enum unit_category {
    CAT_LENGTH,
    CAT_MASS,
    CAT_VOLUME,
    CAT_AREA,
    CAT_TEMPERATURE,
    CAT_TIME,
    CAT_DATA,
    CAT_SPEED,
    CAT_ANGLE
};

enum unit_tag {
    TAG_NONE,
    TAG_DAY,
    TAG_MONTH,
    TAG_YEAR,
    TAG_HOURS_MINUTES,
    TAG_RADIAN,
    TAG_EM,
    TAG_REM
};

enum token_kind {
    T_END,
    T_NUM,
    T_IDENT,
    T_CURRENCY,
    T_DATE,
    T_OP,
    T_LPAREN,
    T_RPAREN,
    T_COMMA,
    T_PERCENT,
    T_BANG,
    T_EQUALS,
    T_ELLIPSIS
};

typedef struct {
    int kind;
    int op;
    const char *text;
    int len;
    double number;
    int digits;
    int currency;
    int64_t minutes;
} token;

enum target_kind { TARGET_UNIT, TARGET_CURRENCY, TARGET_PERCENT };

enum node_kind {
    N_LITERAL,
    N_VARIABLE,
    N_NEGATE,
    N_BINARY,
    N_FACTORIAL,
    N_PERCENT,
    N_ATTACH,
    N_CONVERT,
    N_AS_PERCENT_OF,
    N_CALL,
    N_SERIES,
    N_AGGREGATE,
    N_PREVIOUS,
    N_DATE_KEYWORD,
    N_WEEKDAY,
    N_AGO,
    N_FROM,
    N_PROGRESSION
};

enum function_id {
    F_SQRT,
    F_CBRT,
    F_ABS,
    F_ROUND,
    F_FLOOR,
    F_CEIL,
    F_LN,
    F_LOG,
    F_LOG2,
    F_LOG10,
    F_EXP,
    F_SIN,
    F_COS,
    F_TAN,
    F_ASIN,
    F_ACOS,
    F_ATAN,
    F_SINH,
    F_COSH,
    F_TANH,
    F_MIN,
    F_MAX,
    F_FACT,
    F_GEO,
    F_ARITH,
    F_SUM,
    F_PROD,
    F_AVERAGE
};

typedef struct node {
    int kind;
    int op;
    int direction;
    int target_kind;
    int target_id;
    value literal;
    const char *name;
    int name_len;
    struct node *a;
    struct node *b;
    struct node *c;
    struct node **args;
    int arg_count;
} node;

typedef struct {
    const char *name;
    int len;
    value v;
} binding;

typedef struct {
    int has_value;
    int blank;
    int excluded;
    value v;
} line_info;

typedef struct {
    line_info *lines;
    int line_index;
    binding *variables;
    int variable_count;
    int variable_capacity;
    binding locals[8];
    int local_count;
    int64_t today;
    int64_t now;
    int used_aggregate;
} calc_context;

extern calc_context ctx;

typedef struct {
    char *data;
    int len;
    int cap;
    int overflow;
} text_buffer;

static inline int char_is_digit(char c) { return c >= '0' && c <= '9'; }

static inline int char_is_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

void *arena_alloc(size_t n);
void arena_reset(void);

int word_equals(const char *s, int len, const char *word);
double pow10_exact(int p);
void text_append_n(text_buffer *t, const char *s, int n);
void text_append(text_buffer *t, const char *s);
void text_append_int(text_buffer *t, int64_t v, int min_digits);

int unit_find(const char *s, int len);
int unit_find_area(int length_unit);
int unit_category(int id);
int unit_tag(int id);
int unit_with_tag(int tag);
double unit_to_base(int id, double amount);
double unit_from_base(int id, double base);
const char *unit_display(int id, int plural);
void units_reset_css(void);
void units_set_css(int tag, double px);
double unit_pixel_meters(void);

int currency_find(const char *s, int len);
const char *currency_code(int id);
const char *currency_symbol(int id);
unsigned currency_symbol_bit(int id);
int currency_is_precise(int id);
int currency_convert(int from, int to, double amount, double *out);

int64_t floor_div(int64_t a, int64_t b);
int64_t days_from_civil(int64_t y, int m, int d);
void civil_from_days(int64_t days, int64_t *y, int *m, int *d);
int64_t date_add_months(int64_t minutes, int64_t months);
int date_weekday(int64_t minutes);
int date_from_parts(int64_t y, int m, int d, int allow_buddhist, int64_t *minutes);
int date_from_numeric(int a, int b, int year, int64_t *minutes);
int date_month_from_name(const char *s, int len);
int date_weekday_from_name(const char *s, int len);
void date_format(text_buffer *t, int64_t minutes, int has_time);

int format_value(char *out, int cap, const value *v, unsigned symbol_mask);

int lex_line(const char *s, int len, token **out, unsigned *symbol_mask);
node *parse_tokens(const token *tokens, int count, int strip_labels);
int is_reserved_name(const char *s, int len);
value value_number(double x);
int eval_node(const node *n, value *out);
const binding *context_lookup(const char *s, int len);

#endif
