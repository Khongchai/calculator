#ifndef CALC_H
#define CALC_H

#include <stddef.h>

char *calc_alloc(size_t n);
void calc_free(char *p);
const char *calc_eval(const char *text, size_t len, int target_line, double now_ms, int utc_offset_min);
void calc_set_rate(const char *code, double units_per_usd);
void calc_clear_rates(void);
void calc_set_date_format(const char *order, char sep, int era_offset, int hour12);

#endif
