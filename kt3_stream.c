#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>

#define LINE_SIZE 256

typedef enum { MODE_DETAILED, MODE_COMPACT } OutputMode;

static double calculate_q(double x)
{
    if (x < 1.5) return (x - 1.5) * (x - 1.5) + 8.0;
    if (x <= 3.5) return 2.0 * sqrt(x - 0.5) + 42.0;
    return 3.0 * (x - 3.5) + 60.0;
}

static int control(double x)
{
    return x >= 1.5 && x <= 3.5;
}

/* 1 = valid measurement, 0 = malformed line, -1 = outside sensor range,
   2 = blank/comment line. */
static int parse_line(const char *line, double *x)
{
    char *end;
    double value;

    while (isspace((unsigned char)*line)) ++line;
    if (*line == '\0' || *line == '#') return 2;

    errno = 0;
    value = strtod(line, &end);
    if (line == end || errno == ERANGE || !isfinite(value)) return 0;

    while (isspace((unsigned char)*end)) ++end;
    if (*end == '#') return 0; /* Inline comments are intentionally not accepted. */
    if (*end != '\0') return 0;

    *x = value;
    return (value < 0.5 || value > 5.0) ? -1 : 1;
}

static void usage(const char *program)
{
    printf("Usage: %s --file FILE [--mode detailed|compact]\n", program);
    printf("One pressure value X (bar) per line; blank lines and # comments are ignored.\n");
}

int main(int argc, char **argv)
{
    const char *path = NULL;
    OutputMode mode = MODE_DETAILED;
    FILE *input;
    char line[LINE_SIZE];
    unsigned long line_no = 0, processed = 0, rejected = 0, skipped = 0;
    double x, q;
    int status, i, long_line;

    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            usage(argv[0]);
            return 0;
        } else if (!strcmp(argv[i], "--file") || !strcmp(argv[i], "-f")) {
            if (++i >= argc) { usage(argv[0]); return 2; }
            path = argv[i];
        } else if (!strcmp(argv[i], "--mode")) {
            if (++i >= argc) { usage(argv[0]); return 2; }
            if (!strcmp(argv[i], "detailed")) mode = MODE_DETAILED;
            else if (!strcmp(argv[i], "compact")) mode = MODE_COMPACT;
            else { fprintf(stderr, "Unknown output mode: %s\n", argv[i]); return 2; }
        } else {
            fprintf(stderr, "Unknown argument: %s\n", argv[i]);
            usage(argv[0]);
            return 2;
        }
    }

    if (path == NULL) { usage(argv[0]); return 2; }
    input = fopen(path, "r");
    if (input == NULL) { perror("Cannot open input file"); return 1; }

    printf("Reactor monitoring — streaming file mode\nInput: %s\n", path);
    if (mode == MODE_COMPACT)
        printf("Line | X (bar) | Q (a.u.) | CONTROL | STATE\n");

    while (fgets(line, sizeof line, input) != NULL) {
        size_t len;
        ++line_no;
        len = strlen(line);
        long_line = len > 0 && line[len - 1] != '\n' && !feof(input);
        if (long_line) {
            int ch;
            while ((ch = fgetc(input)) != '\n' && ch != EOF) { }
            ++rejected;
            fprintf(stderr, "Line %lu: record too long; skipped.\n", line_no);
            continue;
        }

        status = parse_line(line, &x);
        if (status == 2) { ++skipped; continue; }
        if (status == 0) {
            ++rejected;
            fprintf(stderr, "Line %lu: invalid record; expected one finite number.\n", line_no);
            continue;
        }
        if (status == -1) {
            ++rejected;
            fprintf(stderr, "Line %lu: X=%.6g is outside [0.5, 5.0] bar.\n", line_no, x);
            continue;
        }

        q = calculate_q(x);
        ++processed;
        if (mode == MODE_DETAILED) {
            printf("Measurement %lu (line %lu): X=%.3f bar, Q=%.2f a.u., CONTROL=%d, STATE=%s\n",
                   processed, line_no, x, q, control(x),
                   control(x) ? "NORMAL" : "DEVIATION");
        } else {
            printf("%4lu | %6.3f | %8.2f | %7d | %s\n", line_no, x, q,
                   control(x), control(x) ? "NORMAL" : "DEVIATION");
        }
    }

    if (ferror(input)) { perror("Input read error"); fclose(input); return 1; }
    if (fclose(input) != 0) { perror("Input close error"); return 1; }
    if (processed + rejected == 0) {
        fprintf(stderr, "Input file is empty (or contains only blank lines/comments).\n");
        return 1;
    }

    printf("Finished: processed=%lu, rejected=%lu, skipped=%lu\n",
           processed, rejected, skipped);
    return rejected ? 2 : 0;
}
