#include "engine.h"

static struct {
    char order[4];
    char separator;
    int era_offset;
    int hour12;
} settings = {"MDY", '/', 0, 1};

void calc_set_date_format(const char *order, char sep, int era_offset, int hour12)
{
    if (order) {
        int counts[3] = {0, 0, 0};
        char upper[3];
        int i = 0;
        for (; i < 3 && order[i]; i++) {
            upper[i] = (char)(order[i] & ~0x20);
            counts[0] += upper[i] == 'D';
            counts[1] += upper[i] == 'M';
            counts[2] += upper[i] == 'Y';
        }
        if (i == 3 && !order[3] && counts[0] == 1 && counts[1] == 1 && counts[2] == 1) {
            for (int k = 0; k < 3; k++) settings.order[k] = upper[k];
        }
    }
    if (sep > ' ') settings.separator = sep;
    settings.era_offset = era_offset > 0 && era_offset < 10000 ? era_offset : 0;
    settings.hour12 = hour12 ? 1 : 0;
}

int64_t floor_div(int64_t a, int64_t b)
{
    int64_t q = a / b;
    if (a % b != 0 && ((a < 0) != (b < 0))) q--;
    return q;
}

int64_t days_from_civil(int64_t y, int m, int d)
{
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void civil_from_days(int64_t days, int64_t *y, int *m, int *d)
{
    days += 719468;
    int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    int64_t doe = days - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    int day = (int)(doy - (153 * mp + 2) / 5 + 1);
    int month = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = yoe + era * 400 + (month <= 2);
    *m = month;
    *d = day;
}

static int days_in_month(int64_t y, int m)
{
    static const int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
    return lengths[m - 1];
}

int64_t date_add_months(int64_t minutes, int64_t months)
{
    int64_t days = floor_div(minutes, 1440);
    int64_t time_of_day = minutes - days * 1440;
    int64_t y;
    int m, d;
    civil_from_days(days, &y, &m, &d);
    int64_t total = y * 12 + (m - 1) + months;
    int64_t new_year = floor_div(total, 12);
    int new_month = (int)(total - new_year * 12) + 1;
    int limit = days_in_month(new_year, new_month);
    if (d > limit) d = limit;
    return days_from_civil(new_year, new_month, d) * 1440 + time_of_day;
}

int date_weekday(int64_t minutes)
{
    int64_t days = floor_div(minutes, 1440);
    int64_t w = (days + 4) % 7;
    return (int)(w < 0 ? w + 7 : w);
}

int date_from_parts(int64_t y, int m, int d, int allow_buddhist, int64_t *minutes)
{
    if (allow_buddhist && settings.era_offset && y >= 2400) y -= settings.era_offset;
    if (m < 1 || m > 12 || d < 1 || d > days_in_month(y, m)) return 0;
    *minutes = days_from_civil(y, m, d) * 1440;
    return 1;
}

int date_from_numeric(int a, int b, int year, int64_t *minutes)
{
    if (settings.order[0] == 'M') return date_from_parts(year, a, b, 1, minutes);
    return date_from_parts(year, b, a, 1, minutes);
}

int date_month_from_name(const char *s, int len)
{
    static const char *const names[] = {"jan", "january", "feb", "february", "mar", "march",
                                         "apr", "april", "may", "may", "jun", "june",
                                         "jul", "july", "aug", "august", "sep", "september",
                                         "oct", "october", "nov", "november", "dec", "december"};
    for (int i = 0; i < 24; i++) {
        if (word_equals(s, len, names[i])) return i / 2 + 1;
    }
    return word_equals(s, len, "sept") ? 9 : 0;
}

int date_weekday_from_name(const char *s, int len)
{
    static const char *const names[] = {"sun", "sunday", "mon", "monday", "tue", "tuesday",
                                         "wed", "wednesday", "thu", "thursday", "fri", "friday",
                                         "sat", "saturday"};
    for (int i = 0; i < 14; i++) {
        if (word_equals(s, len, names[i])) return i / 2;
    }
    if (word_equals(s, len, "tues")) return 2;
    if (word_equals(s, len, "thur") || word_equals(s, len, "thurs")) return 4;
    return -1;
}

void date_format(text_buffer *t, int64_t minutes, int has_time)
{
    int64_t days = floor_div(minutes, 1440);
    int time_of_day = (int)(minutes - days * 1440);
    int64_t y;
    int m, d;
    civil_from_days(days, &y, &m, &d);
    y += settings.era_offset;
    for (int i = 0; i < 3; i++) {
        if (i > 0) text_append_n(t, &settings.separator, 1);
        char part = settings.order[i];
        text_append_int(t, part == 'D' ? d : part == 'M' ? m : y, 1);
    }
    if (!has_time) return;
    int hour = time_of_day / 60;
    int minute = time_of_day % 60;
    if (settings.hour12) {
        text_append(t, ", ");
        text_append_int(t, hour % 12 == 0 ? 12 : hour % 12, 1);
        text_append(t, ":");
        text_append_int(t, minute, 2);
        text_append(t, hour < 12 ? " AM" : " PM");
    } else {
        text_append(t, " ");
        text_append_int(t, hour, 2);
        text_append(t, ":");
        text_append_int(t, minute, 2);
    }
}
