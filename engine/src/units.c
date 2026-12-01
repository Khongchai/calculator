#include <string.h>

#include "engine.h"

typedef struct {
    const char *names;
    const char *display;
    const char *plural;
    double factor;
    double offset;
    unsigned char category;
    unsigned char tag;
    unsigned char exact_case;
} unit_def;

static const unit_def units[] = {
    {"mm|millimeter|millimeters|millimetre|millimetres", "mm", 0, 0.001, 0, CAT_LENGTH, TAG_NONE, 0},
    {"cm|centimeter|centimeters|centimetre|centimetres", "cm", 0, 0.01, 0, CAT_LENGTH, TAG_NONE, 0},
    {"m|meter|meters|metre|metres", "m", 0, 1, 0, CAT_LENGTH, TAG_NONE, 0},
    {"km|kilometer|kilometers|kilometre|kilometres", "km", 0, 1000, 0, CAT_LENGTH, TAG_NONE, 0},
    {"in|inch|inches", "in", 0, 0.0254, 0, CAT_LENGTH, TAG_NONE, 0},
    {"ft|foot|feet", "ft", 0, 0.3048, 0, CAT_LENGTH, TAG_NONE, 0},
    {"yd|yard|yards", "yd", 0, 0.9144, 0, CAT_LENGTH, TAG_NONE, 0},
    {"mi|mile|miles", "mi", 0, 1609.344, 0, CAT_LENGTH, TAG_NONE, 0},
    {"nmi", "nmi", 0, 1852, 0, CAT_LENGTH, TAG_NONE, 0},
    {"px|pixel|pixels", "px", 0, 0.0254 / 96, 0, CAT_LENGTH, TAG_NONE, 0},
    {"pt|point|points", "pt", 0, 0.0254 / 72, 0, CAT_LENGTH, TAG_NONE, 0},
    {"em", "em", 0, 0, 0, CAT_LENGTH, TAG_EM, 0},
    {"rem", "rem", 0, 0, 0, CAT_LENGTH, TAG_REM, 0},
    {"mg|milligram|milligrams", "mg", 0, 0.001, 0, CAT_MASS, TAG_NONE, 0},
    {"g|gram|grams|gramme|grammes", "g", 0, 1, 0, CAT_MASS, TAG_NONE, 0},
    {"kg|kilo|kilos|kilogram|kilograms", "kg", 0, 1000, 0, CAT_MASS, TAG_NONE, 0},
    {"t|tonne|tonnes|ton|tons", "t", 0, 1e6, 0, CAT_MASS, TAG_NONE, 0},
    {"oz|ounce|ounces", "oz", 0, 28.349523125, 0, CAT_MASS, TAG_NONE, 0},
    {"lb|lbs|pound|pounds", "lb", 0, 453.59237, 0, CAT_MASS, TAG_NONE, 0},
    {"st|stone|stones", "st", 0, 6350.29318, 0, CAT_MASS, TAG_NONE, 0},
    {"ml|milliliter|milliliters|millilitre|millilitres", "ml", 0, 0.001, 0, CAT_VOLUME, TAG_NONE, 0},
    {"cl|centiliter|centiliters|centilitre|centilitres", "cl", 0, 0.01, 0, CAT_VOLUME, TAG_NONE, 0},
    {"l|liter|liters|litre|litres", "l", 0, 1, 0, CAT_VOLUME, TAG_NONE, 0},
    {"tsp|teaspoon|teaspoons", "tsp", 0, 0.00492892159375, 0, CAT_VOLUME, TAG_NONE, 0},
    {"tbsp|tablespoon|tablespoons", "tbsp", 0, 0.01478676478125, 0, CAT_VOLUME, TAG_NONE, 0},
    {"cup|cups", "cup", "cups", 0.2365882365, 0, CAT_VOLUME, TAG_NONE, 0},
    {"pint|pints", "pint", "pints", 0.473176473, 0, CAT_VOLUME, TAG_NONE, 0},
    {"qt|quart|quarts", "qt", 0, 0.946352946, 0, CAT_VOLUME, TAG_NONE, 0},
    {"gal|gallon|gallons", "gal", 0, 3.785411784, 0, CAT_VOLUME, TAG_NONE, 0},
    {"m\xC2\xB3|m3", "m\xC2\xB3", 0, 1000, 0, CAT_VOLUME, TAG_NONE, 0},
    {"mm\xC2\xB2|mm2|sqmm", "mm\xC2\xB2", 0, 1e-6, 0, CAT_AREA, TAG_NONE, 0},
    {"cm\xC2\xB2|cm2|sqcm", "cm\xC2\xB2", 0, 1e-4, 0, CAT_AREA, TAG_NONE, 0},
    {"m\xC2\xB2|m2|sqm", "m\xC2\xB2", 0, 1, 0, CAT_AREA, TAG_NONE, 0},
    {"km\xC2\xB2|km2|sqkm", "km\xC2\xB2", 0, 1e6, 0, CAT_AREA, TAG_NONE, 0},
    {"in\xC2\xB2|in2", "in\xC2\xB2", 0, 0.00064516, 0, CAT_AREA, TAG_NONE, 0},
    {"ft\xC2\xB2|ft2|sqft", "ft\xC2\xB2", 0, 0.09290304, 0, CAT_AREA, TAG_NONE, 0},
    {"yd\xC2\xB2|yd2", "yd\xC2\xB2", 0, 0.83612736, 0, CAT_AREA, TAG_NONE, 0},
    {"mi\xC2\xB2|mi2", "mi\xC2\xB2", 0, 2589988.110336, 0, CAT_AREA, TAG_NONE, 0},
    {"ha|hectare|hectares", "ha", 0, 1e4, 0, CAT_AREA, TAG_NONE, 0},
    {"acre|acres|ac", "acre", "acres", 4046.8564224, 0, CAT_AREA, TAG_NONE, 0},
    {"K", "K", 0, 1, 0, CAT_TEMPERATURE, TAG_NONE, 1},
    {"kelvin|kelvins", "K", 0, 1, 0, CAT_TEMPERATURE, TAG_NONE, 0},
    {"\xC2\xB0" "c|c|celsius|centigrade", "\xC2\xB0" "C", 0, 1, 273.15, CAT_TEMPERATURE, TAG_NONE, 0},
    {"\xC2\xB0" "f|f|fahrenheit", "\xC2\xB0" "F", 0, 5.0 / 9.0, 255.37222222222222, CAT_TEMPERATURE, TAG_NONE, 0},
    {"ms|millisecond|milliseconds", "ms", 0, 0.001, 0, CAT_TIME, TAG_NONE, 0},
    {"s|sec|secs|second|seconds", "s", 0, 1, 0, CAT_TIME, TAG_NONE, 0},
    {"min|mins|minute|minutes", "min", 0, 60, 0, CAT_TIME, TAG_NONE, 0},
    {"h|hr|hrs|hour|hours", "h", 0, 3600, 0, CAT_TIME, TAG_NONE, 0},
    {"day|days|d", "day", "days", 86400, 0, CAT_TIME, TAG_DAY, 0},
    {"wk|wks|week|weeks", "week", "weeks", 604800, 0, CAT_TIME, TAG_NONE, 0},
    {"mo|month|months", "month", "months", 2629746, 0, CAT_TIME, TAG_MONTH, 0},
    {"yr|yrs|year|years", "year", "years", 31556952, 0, CAT_TIME, TAG_YEAR, 0},
    {"", "min", 0, 60, 0, CAT_TIME, TAG_HOURS_MINUTES, 1},
    {"b", "b", 0, 0.125, 0, CAT_DATA, TAG_NONE, 1},
    {"bit|bits", "b", 0, 0.125, 0, CAT_DATA, TAG_NONE, 0},
    {"B", "B", 0, 1, 0, CAT_DATA, TAG_NONE, 1},
    {"byte|bytes", "B", 0, 1, 0, CAT_DATA, TAG_NONE, 0},
    {"KB|kB|kilobyte|kilobytes", "KB", 0, 1e3, 0, CAT_DATA, TAG_NONE, 0},
    {"MB|megabyte|megabytes", "MB", 0, 1e6, 0, CAT_DATA, TAG_NONE, 0},
    {"GB|gigabyte|gigabytes", "GB", 0, 1e9, 0, CAT_DATA, TAG_NONE, 0},
    {"TB|terabyte|terabytes", "TB", 0, 1e12, 0, CAT_DATA, TAG_NONE, 0},
    {"PB|petabyte|petabytes", "PB", 0, 1e15, 0, CAT_DATA, TAG_NONE, 0},
    {"KiB|kibibyte|kibibytes", "KiB", 0, 1024, 0, CAT_DATA, TAG_NONE, 0},
    {"MiB|mebibyte|mebibytes", "MiB", 0, 1048576, 0, CAT_DATA, TAG_NONE, 0},
    {"GiB|gibibyte|gibibytes", "GiB", 0, 1073741824, 0, CAT_DATA, TAG_NONE, 0},
    {"TiB|tebibyte|tebibytes", "TiB", 0, 1099511627776.0, 0, CAT_DATA, TAG_NONE, 0},
    {"Kb|kilobit|kilobits", "Kb", 0, 125, 0, CAT_DATA, TAG_NONE, 1},
    {"Mb|megabit|megabits", "Mb", 0, 125000, 0, CAT_DATA, TAG_NONE, 1},
    {"Gb|gigabit|gigabits", "Gb", 0, 1.25e8, 0, CAT_DATA, TAG_NONE, 1},
    {"m/s|mps", "m/s", 0, 1, 0, CAT_SPEED, TAG_NONE, 0},
    {"km/h|km/hr|kmh|kph", "km/h", 0, 1 / 3.6, 0, CAT_SPEED, TAG_NONE, 0},
    {"mph|mi/h", "mph", 0, 0.44704, 0, CAT_SPEED, TAG_NONE, 0},
    {"knot|knots|kn|kt", "knot", "knots", 1852.0 / 3600.0, 0, CAT_SPEED, TAG_NONE, 0},
    {"ft/s|fps", "ft/s", 0, 0.3048, 0, CAT_SPEED, TAG_NONE, 0},
    {"rad|radian|radians", "rad", 0, 1, 0, CAT_ANGLE, TAG_RADIAN, 0},
    {"\xC2\xB0|deg|degree|degrees", "deg", 0, 3.14159265358979323846 / 180, 0, CAT_ANGLE, TAG_NONE, 0},
};

static double css_em = 16;
static double css_rem = 16;

static int unit_count(void) { return (int)(sizeof units / sizeof units[0]); }

static int names_match(const char *names, const char *s, int len, int insensitive)
{
    const char *p = names;
    while (*p) {
        const char *end = p;
        while (*end && *end != '|') end++;
        int n = (int)(end - p);
        if (n == len) {
            int same = 1;
            for (int i = 0; i < n && same; i++) {
                char a = p[i];
                char b = s[i];
                if (insensitive) {
                    if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
                    if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
                }
                same = a == b;
            }
            if (same) return 1;
        }
        p = *end ? end + 1 : end;
    }
    return 0;
}

int unit_find(const char *s, int len)
{
    if (len <= 0) return -1;
    for (int i = 0; i < unit_count(); i++) {
        if (names_match(units[i].names, s, len, 0)) return i;
    }
    for (int i = 0; i < unit_count(); i++) {
        if (!units[i].exact_case && names_match(units[i].names, s, len, 1)) return i;
    }
    return -1;
}

int unit_find_area(int length_unit)
{
    if (length_unit < 0 || units[length_unit].category != CAT_LENGTH) return -1;
    char name[16];
    int n = (int)strlen(units[length_unit].display);
    if (n > 10) return -1;
    memcpy(name, units[length_unit].display, (size_t)n);
    memcpy(name + n, "\xC2\xB2", 2);
    for (int i = 0; i < unit_count(); i++) {
        if (units[i].category == CAT_AREA && strlen(units[i].display) == (size_t)n + 2 &&
            memcmp(units[i].display, name, (size_t)n + 2) == 0) {
            return i;
        }
    }
    return -1;
}

int unit_category(int id) { return units[id].category; }

int unit_tag(int id) { return units[id].tag; }

int unit_with_tag(int tag)
{
    for (int i = 0; i < unit_count(); i++) {
        if (units[i].tag == tag) return i;
    }
    return -1;
}

double unit_pixel_meters(void) { return 0.0254 / 96; }

static double unit_factor(int id)
{
    if (units[id].tag == TAG_EM) return css_em * unit_pixel_meters();
    if (units[id].tag == TAG_REM) return css_rem * unit_pixel_meters();
    return units[id].factor;
}

double unit_to_base(int id, double amount) { return amount * unit_factor(id) + units[id].offset; }

double unit_from_base(int id, double base) { return (base - units[id].offset) / unit_factor(id); }

const char *unit_display(int id, int plural)
{
    if (plural && units[id].plural) return units[id].plural;
    return units[id].display;
}

void units_reset_css(void)
{
    css_em = 16;
    css_rem = 16;
}

void units_set_css(int tag, double px)
{
    if (!(px > 0)) return;
    if (tag == TAG_EM) css_em = px;
    if (tag == TAG_REM) css_rem = px;
}
