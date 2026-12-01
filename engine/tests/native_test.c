#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/calc.h"

static const double FIXED_NOW_MS = 1796022300000.0;
static const int FIXED_UTC_OFFSET_MIN = 420;

static int apply_directive(const char *line)
{
    if (strcmp(line, "!locale us") == 0) {
        calc_set_date_format("MDY", '/', 0, 1);
    } else if (strcmp(line, "!locale th") == 0) {
        calc_set_date_format("DMY", '/', 543, 0);
    } else if (strcmp(line, "!locale iso") == 0) {
        calc_set_date_format("YMD", '-', 0, 0);
    } else if (strcmp(line, "!rates none") == 0) {
        calc_clear_rates();
    } else if (strcmp(line, "!rates fixed") == 0) {
        static const struct {
            const char *code;
            double rate;
        } rates[] = {{"THB", 35.872}, {"EUR", 0.92},      {"GBP", 0.79},     {"JPY", 151.3},
                     {"BTC", 0.0000105}, {"ETH", 0.00028}, {"XAU", 0.000377}, {"XAG", 0.0323}};
        calc_clear_rates();
        for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) calc_set_rate(rates[i].code, rates[i].rate);
    } else {
        return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "tests/cases.txt";
    FILE *file = fopen(path, "r");
    if (!file) {
        fprintf(stderr, "cannot open %s\n", path);
        return 2;
    }
    calc_set_date_format("MDY", '/', 0, 1);
    apply_directive("!rates fixed");
    static char input[65536];
    size_t input_len = 0;
    int input_lines = 0;
    int block_start = 0;
    int line_number = 0;
    int passed = 0;
    int failed = 0;
    char line[4096];
    while (fgets(line, sizeof line, file)) {
        line_number++;
        size_t n = strlen(line);
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (n == 0) continue;
        if (line[0] == '>' && (line[1] == 0 || line[1] == ' ')) {
            const char *content = line[1] ? line + 2 : "";
            size_t content_len = strlen(content);
            if (input_lines == 0) block_start = line_number;
            if (input_lines > 0) input[input_len++] = '\n';
            memcpy(input + input_len, content, content_len);
            input_len += content_len;
            input_lines++;
            continue;
        }
        int expect_none = strcmp(line, "!none") == 0;
        if (expect_none || (line[0] == '=' && line[1] == ' ')) {
            if (input_lines == 0) {
                printf("line %d: result without input\n", line_number);
                failed++;
                continue;
            }
            const char *expected = expect_none ? NULL : line + 2;
            const char *got = calc_eval(input, input_len, input_lines - 1, FIXED_NOW_MS, FIXED_UTC_OFFSET_MIN);
            int ok = expected ? (got && strcmp(got, expected) == 0) : got == NULL;
            if (ok) {
                passed++;
            } else {
                failed++;
                input[input_len] = 0;
                printf("FAIL line %d\n  input:    %s\n  expected: %s\n  got:      %s\n", block_start, input,
                       expected ? expected : "(none)", got ? got : "(none)");
            }
            input_len = 0;
            input_lines = 0;
            continue;
        }
        if (line[0] == '!' && apply_directive(line)) continue;
        printf("line %d: unrecognized line: %s\n", line_number, line);
        failed++;
    }
    fclose(file);
    printf("native: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
