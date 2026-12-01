#include <math.h>
#include <string.h>

#include "engine.h"

value value_number(double x)
{
    value v;
    memset(&v, 0, sizeof v);
    v.kind = V_NUM;
    v.amount = x;
    return v;
}

static value value_date(int64_t minutes, int has_time)
{
    value v = value_number(0);
    v.kind = V_DATE;
    v.minutes = minutes;
    v.has_time = has_time;
    return v;
}

static int is_scalable(int kind) { return kind == V_UNIT || kind == V_CUR; }

static int plain_number(const value *v, double *x)
{
    if (v->kind != V_NUM && v->kind != V_PCT) return 0;
    *x = v->amount;
    return 1;
}

static int is_duration(const value *v) { return v->kind == V_UNIT && unit_category(v->unit) == CAT_TIME; }

static int align(value *v, const value *reference)
{
    if (v->kind != reference->kind) return 0;
    if (reference->kind == V_UNIT) {
        if (v->unit == reference->unit) return 1;
        if (unit_category(v->unit) != unit_category(reference->unit)) return 0;
        v->amount = unit_from_base(reference->unit, unit_to_base(v->unit, v->amount));
        v->unit = reference->unit;
        return 1;
    }
    if (reference->kind == V_CUR) {
        double converted;
        if (!currency_convert(v->unit, reference->unit, v->amount, &converted)) return 0;
        v->amount = converted;
        v->unit = reference->unit;
        return 1;
    }
    return reference->kind == V_NUM || reference->kind == V_PCT;
}

static int shift_date(value date, value duration, int sign, value *out)
{
    if (date.kind != V_DATE || !is_duration(&duration)) return 0;
    int tag = unit_tag(duration.unit);
    if ((tag == TAG_MONTH || tag == TAG_YEAR) && duration.amount == floor(duration.amount) &&
        fabs(duration.amount) < 1e6) {
        int64_t months = (int64_t)duration.amount * (tag == TAG_YEAR ? 12 : 1) * sign;
        date.minutes = date_add_months(date.minutes, months);
    } else {
        double minutes = floor(unit_to_base(duration.unit, duration.amount) / 60 + 0.5);
        if (!(fabs(minutes) < 1e12)) return 0;
        int64_t delta = (int64_t)minutes * sign;
        date.minutes += delta;
        if (delta % 1440 != 0) date.has_time = 1;
    }
    *out = date;
    return 1;
}

static int add_dates(value a, value b, int sign, value *out)
{
    if (a.kind == V_DATE && b.kind == V_DATE) {
        if (sign > 0) return 0;
        int64_t difference = a.minutes - b.minutes;
        value r = value_number(0);
        r.kind = V_UNIT;
        if (!a.has_time && !b.has_time) {
            r.unit = unit_with_tag(TAG_DAY);
            r.amount = (double)(difference / 1440);
        } else {
            r.unit = unit_with_tag(TAG_HOURS_MINUTES);
            r.amount = (double)difference;
        }
        *out = r;
        return 1;
    }
    if (a.kind == V_DATE) return shift_date(a, b, sign, out);
    if (sign > 0) return shift_date(b, a, 1, out);
    return 0;
}

static int add_values(value a, value b, int sign, value *out)
{
    if (a.kind == V_DATE || b.kind == V_DATE) return add_dates(a, b, sign, out);
    if (b.kind == V_PCT) {
        if (a.kind == V_PCT) {
            a.amount += sign * b.amount;
        } else {
            a.amount *= 1 + sign * b.amount;
        }
        *out = a;
        return 1;
    }
    if (a.kind == V_PCT) return 0;
    if (a.kind == V_NUM && b.kind != V_NUM) {
        b.amount = a.amount + sign * b.amount;
        *out = b;
        return 1;
    }
    if (b.kind != V_NUM && !align(&b, &a)) return 0;
    a.amount += sign * b.amount;
    *out = a;
    return 1;
}

static int multiply(value a, value b, value *out)
{
    if (a.kind == V_DATE || b.kind == V_DATE) return 0;
    if (is_scalable(a.kind) && is_scalable(b.kind)) return 0;
    if (is_scalable(b.kind)) {
        b.amount *= a.amount;
        *out = b;
        return 1;
    }
    a.amount *= b.amount;
    *out = a;
    return 1;
}

static int divide(value a, value b, value *out)
{
    if (a.kind == V_DATE || b.kind == V_DATE) return 0;
    if (is_scalable(b.kind)) {
        if (!is_scalable(a.kind) || !align(&b, &a) || b.amount == 0) return 0;
        *out = value_number(a.amount / b.amount);
        return 1;
    }
    if (b.amount == 0) return 0;
    a.amount /= b.amount;
    if (a.kind == V_PCT && b.kind == V_PCT) a.kind = V_NUM;
    *out = a;
    return 1;
}

static int modulo(value a, value b, value *out)
{
    if (a.kind == V_DATE || b.kind == V_DATE) return 0;
    if (is_scalable(b.kind) && (!is_scalable(a.kind) || !align(&b, &a))) return 0;
    if (b.amount == 0) return 0;
    a.amount = a.amount - b.amount * floor(a.amount / b.amount);
    *out = a;
    return 1;
}

static int power(value a, value b, value *out)
{
    double x, y;
    if (!plain_number(&a, &x) || !plain_number(&b, &y)) return 0;
    *out = value_number(pow(x, y));
    return 1;
}

static int percent_operation(int op, value a, value b, value *out)
{
    if (a.kind != V_PCT || b.kind == V_DATE) return 0;
    if (op == 'o') b.amount *= a.amount;
    if (op == 'f') b.amount *= 1 - a.amount;
    if (op == 'n') b.amount *= 1 + a.amount;
    *out = b;
    return 1;
}

static int factorial(double x, double *out)
{
    if (x < 0 || x != floor(x) || x > 170) return 0;
    double r = 1;
    for (int i = 2; i <= (int)x; i++) r *= i;
    *out = r;
    return 1;
}

static int convert(value a, int kind, int id, value *out)
{
    if (kind == TARGET_PERCENT) {
        if (a.kind != V_NUM && a.kind != V_PCT) return 0;
        a.kind = V_PCT;
        *out = a;
        return 1;
    }
    int wanted = kind == TARGET_UNIT ? V_UNIT : V_CUR;
    if (a.kind == V_NUM) {
        a.kind = wanted;
        a.unit = id;
        *out = a;
        return 1;
    }
    if (a.kind != wanted) return 0;
    value reference = a;
    reference.unit = id;
    if (!align(&a, &reference)) return 0;
    *out = a;
    return 1;
}

static int sum_fold(value *acc, value v)
{
    if ((acc->kind == V_PCT) != (v.kind == V_PCT)) return 0;
    return add_values(*acc, v, 1, acc);
}

static int eval_aggregate(int kind, value *out)
{
    ctx.used_aggregate = 1;
    int start = ctx.line_index;
    while (start > 0 && !ctx.lines[start - 1].blank) start--;
    value acc = value_number(0);
    int count = 0;
    for (int i = start; i < ctx.line_index; i++) {
        line_info *line = &ctx.lines[i];
        if (!line->has_value || line->excluded || line->v.kind == V_DATE) continue;
        if (count == 0) {
            acc = line->v;
        } else if (!sum_fold(&acc, line->v)) {
            return 0;
        }
        count++;
    }
    if (kind == 1) {
        if (count == 0) return 0;
        return divide(acc, value_number(count), out);
    }
    *out = acc;
    return 1;
}

static int angle_argument(const value *v, double *x)
{
    if (plain_number(v, x)) return 1;
    if (v->kind == V_UNIT && unit_category(v->unit) == CAT_ANGLE) {
        *x = unit_to_base(v->unit, v->amount);
        return 1;
    }
    return 0;
}

static int round_value(int function, value v, const value *places, value *out)
{
    double digits = 0;
    if (v.kind == V_DATE) return 0;
    if (places && (!plain_number(places, &digits) || digits != floor(digits) || fabs(digits) > 15)) return 0;
    double scale = v.kind == V_PCT ? 100 : 1;
    double x = v.amount * scale;
    double factor = pow(10, digits);
    double y = x * factor;
    if (function == F_ROUND) y = y < 0 ? -floor(-y + 0.5) : floor(y + 0.5);
    if (function == F_FLOOR) y = floor(y);
    if (function == F_CEIL) y = ceil(y);
    if (function == F_ABS) y = fabs(y);
    v.amount = y / factor / scale;
    *out = v;
    return 1;
}

static int extreme(int function, const value *args, int count, value *out)
{
    if (count < 1) return 0;
    value best = args[0];
    if (best.kind == V_DATE) return 0;
    for (int i = 1; i < count; i++) {
        value v = args[i];
        if (!align(&v, &best)) return 0;
        if (function == F_MIN ? v.amount < best.amount : v.amount > best.amount) best = v;
    }
    *out = best;
    return 1;
}

static int geometric(const value *args, int count, value *out)
{
    double r, n, factor;
    if ((count != 2 && count != 3) || args[0].kind == V_DATE || !plain_number(&args[1], &r)) return 0;
    if (count == 2) {
        if (!(fabs(r) < 1)) return 0;
        factor = 1 / (1 - r);
    } else {
        if (!plain_number(&args[2], &n) || n < 0 || n != floor(n)) return 0;
        factor = r == 1 ? n : (1 - pow(r, n)) / (1 - r);
    }
    value a = args[0];
    a.amount *= factor;
    *out = a;
    return 1;
}

static int arithmetic(const value *args, int count, value *out)
{
    double n;
    if (count != 3 || !plain_number(&args[2], &n) || n < 0 || n != floor(n)) return 0;
    value first, rest;
    if (!multiply(args[0], value_number(n), &first)) return 0;
    if (!multiply(args[1], value_number(n * (n - 1) / 2), &rest)) return 0;
    return add_values(first, rest, 1, out);
}

static int fold_list(int function, const value *args, int count, value *out)
{
    if (count < 1) return 0;
    value acc = args[0];
    for (int i = 1; i < count; i++) {
        int ok = function == F_PROD ? multiply(acc, args[i], &acc) : sum_fold(&acc, args[i]);
        if (!ok) return 0;
    }
    if (function == F_AVERAGE) return divide(acc, value_number(count), out);
    *out = acc;
    return 1;
}

static int unary_math(int function, const value *args, int count, value *out)
{
    double x;
    if (count == 2 && function == F_LOG) {
        double base;
        if (!plain_number(&args[0], &x) || !plain_number(&args[1], &base)) return 0;
        *out = value_number(log(x) / log(base));
        return 1;
    }
    if (count != 1) return 0;
    int trig = function == F_SIN || function == F_COS || function == F_TAN;
    if (trig ? !angle_argument(&args[0], &x) : !plain_number(&args[0], &x)) return 0;
    double r;
    switch (function) {
    case F_SQRT: r = sqrt(x); break;
    case F_CBRT: r = cbrt(x); break;
    case F_LN: r = log(x); break;
    case F_LOG:
    case F_LOG10: r = log10(x); break;
    case F_LOG2: r = log2(x); break;
    case F_EXP: r = exp(x); break;
    case F_SIN: r = sin(x); break;
    case F_COS: r = cos(x); break;
    case F_TAN: r = tan(x); break;
    case F_ASIN: r = asin(x); break;
    case F_ACOS: r = acos(x); break;
    case F_ATAN: r = atan(x); break;
    case F_SINH: r = sinh(x); break;
    case F_COSH: r = cosh(x); break;
    case F_TANH: r = tanh(x); break;
    case F_FACT:
        if (!factorial(x, &r)) return 0;
        break;
    default: return 0;
    }
    *out = value_number(r);
    return 1;
}

static int eval_call(const node *n, value *out)
{
    value args[16];
    int count = n->arg_count;
    if (count > 16) return 0;
    for (int i = 0; i < count; i++) {
        if (!eval_node(n->args[i], &args[i])) return 0;
    }
    switch (n->op) {
    case F_ROUND:
    case F_FLOOR:
    case F_CEIL:
    case F_ABS:
        if (count != 1 && !(count == 2 && n->op == F_ROUND)) return 0;
        return round_value(n->op, args[0], count == 2 ? &args[1] : NULL, out);
    case F_MIN:
    case F_MAX:
        return extreme(n->op, args, count, out);
    case F_GEO:
        return geometric(args, count, out);
    case F_ARITH:
        return arithmetic(args, count, out);
    case F_SUM:
    case F_PROD:
    case F_AVERAGE:
        return fold_list(n->op, args, count, out);
    default:
        return unary_math(n->op, args, count, out);
    }
}

static int series_term(const node *body, binding *local, double k, double *term)
{
    value v;
    local->v = value_number(k);
    if (!eval_node(body, &v) || v.kind != V_NUM) return 0;
    *term = v.amount;
    return 1;
}

static int infinite_sum(const node *body, binding *local, double from, value *out)
{
    double terms[4];
    for (int i = 0; i < 4; i++) {
        if (!series_term(body, local, from + i, &terms[i])) return 0;
    }
    int geometric_terms = terms[0] != 0 && terms[1] != 0 && terms[2] != 0;
    double ratio = geometric_terms ? terms[1] / terms[0] : 0;
    for (int i = 2; i < 4 && geometric_terms; i++) {
        if (fabs(terms[i] / terms[i - 1] - ratio) > 1e-12 * fabs(ratio)) geometric_terms = 0;
    }
    if (geometric_terms) {
        if (!(fabs(ratio) < 1)) return 0;
        *out = value_number(terms[0] / (1 - ratio));
        return 1;
    }
    double total = 0;
    for (int i = 0; i < 1000000; i++) {
        double term;
        if (!series_term(body, local, from + i, &term)) return 0;
        total += term;
        if (fabs(term) <= 1e-15 * fabs(total)) {
            *out = value_number(total);
            return 1;
        }
    }
    return 0;
}

static int finite_series(const node *n, binding *local, double from, double to, value *out)
{
    double count = to - from + 1;
    if (count > 1e6) return 0;
    if (count <= 0) {
        *out = value_number(n->op == F_PROD ? 1 : 0);
        return 1;
    }
    value acc = value_number(0);
    for (double k = from; k <= to; k++) {
        value v;
        local->v = value_number(k);
        if (!eval_node(n->c, &v)) return 0;
        if (k == from) {
            acc = v;
        } else if (!(n->op == F_PROD ? multiply(acc, v, &acc) : sum_fold(&acc, v))) {
            return 0;
        }
    }
    *out = acc;
    return 1;
}

static int eval_series(const node *n, value *out)
{
    value from_value, to_value;
    double from, to;
    if (!eval_node(n->a, &from_value)) return 0;
    if (n->b->kind == N_LITERAL && n->b->literal.kind == V_NUM && isinf(n->b->literal.amount)) {
        to_value = n->b->literal;
    } else if (!eval_node(n->b, &to_value)) {
        return 0;
    }
    if (!plain_number(&from_value, &from) || !plain_number(&to_value, &to)) return 0;
    if (!isfinite(from) || from != floor(from) || isnan(to) || to == -INFINITY) return 0;
    if (isfinite(to) && to != floor(to)) return 0;
    if (ctx.local_count >= 8) return 0;
    binding *local = &ctx.locals[ctx.local_count++];
    local->name = n->name;
    local->len = n->name_len;
    local->v = value_number(from);
    int ok;
    if (isinf(to)) {
        ok = n->op == F_SUM && infinite_sum(n->c, local, from, out);
    } else {
        ok = finite_series(n, local, from, to, out);
    }
    ctx.local_count--;
    return ok;
}

static int same_amount(double a, double b) { return fabs(a - b) <= 1e-9 * fmax(1, fmax(fabs(a), fabs(b))); }

static int whole_count(double n, int at_least, double *out)
{
    double rounded = floor(n + 0.5);
    if (!same_amount(n, rounded) || rounded < at_least) return 0;
    *out = rounded;
    return 1;
}

static int arithmetic_progression(const double *x, int count, const double *last, double *out)
{
    double step = x[1] - x[0];
    for (int i = 2; i < count; i++) {
        if (!same_amount(x[i] - x[i - 1], step)) return 0;
    }
    double n;
    if (!last || step == 0 || !whole_count((*last - x[0]) / step + 1, count, &n)) return 0;
    *out = n * (x[0] + *last) / 2;
    return 1;
}

static int geometric_progression(const double *x, int count, const double *last, double *out)
{
    if (x[0] == 0) return 0;
    double ratio = x[1] / x[0];
    for (int i = 2; i < count; i++) {
        if (x[i - 1] == 0 || !same_amount(x[i] / x[i - 1], ratio)) return 0;
    }
    if (!last) {
        if (!(fabs(ratio) < 1)) return 0;
        *out = x[0] / (1 - ratio);
        return 1;
    }
    double n;
    if (ratio == 0 || fabs(ratio) == 1) return 0;
    if (!whole_count(log(fabs(*last / x[0])) / log(fabs(ratio)) + 1, count, &n)) return 0;
    if (!same_amount(x[0] * pow(ratio, n - 1), *last)) return 0;
    *out = x[0] * (1 - pow(ratio, n)) / (1 - ratio);
    return 1;
}

static int eval_progression(const node *n, value *out)
{
    value first;
    double x[16];
    double last;
    if (!eval_node(n->args[0], &first) || first.kind == V_DATE || first.kind == V_PCT) return 0;
    for (int i = 0; i < n->arg_count; i++) {
        value v;
        if (!eval_node(n->args[i], &v) || !align(&v, &first)) return 0;
        x[i] = v.amount;
    }
    if (n->c) {
        value v;
        if (!eval_node(n->c, &v) || !align(&v, &first)) return 0;
        last = v.amount;
    }
    const double *end = n->c ? &last : NULL;
    double total;
    if (!arithmetic_progression(x, n->arg_count, end, &total) && !geometric_progression(x, n->arg_count, end, &total)) {
        return 0;
    }
    first.amount = total;
    *out = first;
    return 1;
}

static int eval_weekday(const node *n, value *out)
{
    int today = date_weekday(ctx.today);
    int delta;
    if (n->direction > 0) {
        delta = (n->op - today + 7) % 7;
    } else {
        delta = (today - n->op + 7) % 7;
    }
    if (delta == 0) delta = 7;
    *out = value_date(ctx.today + (int64_t)n->direction * delta * 1440, 0);
    return 1;
}

static int eval_date_keyword(int keyword, value *out)
{
    switch (keyword) {
    case 0: *out = value_date(ctx.today, 0); return 1;
    case 1: *out = value_date(ctx.now, 1); return 1;
    case 2: *out = value_date(ctx.today + 1440, 0); return 1;
    case 3: *out = value_date(ctx.today - 1440, 0); return 1;
    default: return 0;
    }
}

static int eval_ago(value duration, value *out)
{
    if (!is_duration(&duration)) return 0;
    int sub_day = unit_to_base(duration.unit, 1) < 86400;
    return shift_date(value_date(sub_day ? ctx.now : ctx.today, sub_day), duration, -1, out);
}

static int eval_binary(int op, value a, value b, value *out)
{
    switch (op) {
    case '+': return add_values(a, b, 1, out);
    case '-': return add_values(a, b, -1, out);
    case '*': return multiply(a, b, out);
    case '/': return divide(a, b, out);
    case 'm': return modulo(a, b, out);
    case '^': return power(a, b, out);
    case 'o':
    case 'f':
    case 'n': return percent_operation(op, a, b, out);
    default: return 0;
    }
}

static int eval_inner(const node *n, value *out)
{
    value a, b;
    switch (n->kind) {
    case N_LITERAL:
        *out = n->literal;
        return 1;
    case N_VARIABLE: {
        const binding *found = context_lookup(n->name, n->name_len);
        if (!found) return 0;
        *out = found->v;
        return 1;
    }
    case N_NEGATE:
        if (!eval_node(n->a, &a) || a.kind == V_DATE) return 0;
        a.amount = -a.amount;
        *out = a;
        return 1;
    case N_BINARY:
        if (!eval_node(n->a, &a) || !eval_node(n->b, &b)) return 0;
        return eval_binary(n->op, a, b, out);
    case N_FACTORIAL: {
        double r;
        if (!eval_node(n->a, &a) || a.kind != V_NUM || !factorial(a.amount, &r)) return 0;
        *out = value_number(r);
        return 1;
    }
    case N_PERCENT:
        if (!eval_node(n->a, &a) || a.kind != V_NUM) return 0;
        a.kind = V_PCT;
        a.amount /= 100;
        *out = a;
        return 1;
    case N_ATTACH:
        if (!eval_node(n->a, &a) || a.kind != V_NUM) return 0;
        return convert(a, n->target_kind, n->target_id, out);
    case N_CONVERT:
        if (!eval_node(n->a, &a)) return 0;
        return convert(a, n->target_kind, n->target_id, out);
    case N_AS_PERCENT_OF:
        if (!eval_node(n->a, &a) || !eval_node(n->b, &b)) return 0;
        if (a.kind == V_DATE || !align(&a, &b) || b.amount == 0) return 0;
        a = value_number(a.amount / b.amount);
        a.kind = V_PCT;
        *out = a;
        return 1;
    case N_CALL:
        return eval_call(n, out);
    case N_SERIES:
        return eval_series(n, out);
    case N_PROGRESSION:
        return eval_progression(n, out);
    case N_AGGREGATE:
        return eval_aggregate(n->op, out);
    case N_PREVIOUS:
        if (ctx.line_index == 0 || !ctx.lines[ctx.line_index - 1].has_value) return 0;
        *out = ctx.lines[ctx.line_index - 1].v;
        return 1;
    case N_DATE_KEYWORD:
        return eval_date_keyword(n->op, out);
    case N_WEEKDAY:
        return eval_weekday(n, out);
    case N_AGO:
        if (!eval_node(n->a, &a)) return 0;
        return eval_ago(a, out);
    case N_FROM:
        if (!eval_node(n->a, &a) || !eval_node(n->b, &b)) return 0;
        return shift_date(b, a, 1, out);
    default:
        return 0;
    }
}

int eval_node(const node *n, value *out)
{
    static int depth;
    if (!n || depth >= 400) return 0;
    depth++;
    int ok = eval_inner(n, out);
    depth--;
    if (!ok) return 0;
    if (out->kind == V_DATE) return 1;
    return isfinite(out->amount);
}
