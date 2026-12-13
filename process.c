#include "process.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define DATA_LINE_SIZE 256

/* Calculates Q according to the three branches of the piecewise model. */
double calculate_q(double x)
{
    if (x < 1.5) return (x - 1.5) * (x - 1.5) + 8.0;
    if (x <= 3.5) return 2.0 * sqrt(x - 0.5) + 42.0;
    return 3.0 * (x - 3.5) + 60.0;
}

/* Classifies x using configurable inclusive nominal limits. */
ProcessState control(double x, double low, double high)
{
    return (x >= low && x <= high) ? STATE_NOMINAL : STATE_DEVIATION;
}

/* Parses one row, computes Q and CONTROL, and updates aggregate statistics. */
void process_line(const char *line, unsigned long line_no,
                  double low, double high, OutputMode mode,
                  Statistics *stats)
{
    double x = 0.0, q;
    ProcessState state;
    ParseStatus parsed = parse_line(line, &x);

    if (parsed == PARSE_SKIP) {
        ++stats->skipped;
        return;
    }
    if (parsed != PARSE_VALID) {
        ++stats->rejected;
        if (parsed == PARSE_OUT_OF_RANGE)
            fprintf(stderr, "Строка %lu: X=%.6g вне диапазона [0.5; 5.0].\n", line_no, x);
        else
            fprintf(stderr, "Строка %lu: некорректная запись.\n", line_no);
        return;
    }

    q = calculate_q(x);
    state = control(x, low, high);
    ++stats->processed;
    stats->sum_q += q;
    if (stats->processed == 1 || q < stats->min_q) stats->min_q = q;
    if (stats->processed == 1 || q > stats->max_q) stats->max_q = q;

    if (mode == MODE_COMPACT)
        printf("%6lu | %6.3f | %11.2f | %7d | %s\n", line_no, x, q,
               state == STATE_NOMINAL,
               state == STATE_NOMINAL ? "ШТАТНЫЙ" : "ОТКЛОНЕНИЕ");
    else
        printf("Строка %lu: X=%.3f бар, Q=%.2f усл. ед., CONTROL=%d, STATE=%s\n",
               line_no, x, q, state == STATE_NOMINAL,
               state == STATE_NOMINAL ? "ШТАТНЫЙ" : "ОТКЛОНЕНИЕ");
}

/* Reads a file/stdin incrementally, handles a final line without newline, and summarizes. */
int process_file(const char *path, double low, double high, OutputMode mode)
{
    FILE *input;
    char line[DATA_LINE_SIZE];
    unsigned long line_no = 0;
    int must_close;
    Statistics stats = {0, 0, 0, 0.0, 0.0, 0.0};

    input = open_input(path, &must_close);
    if (input == NULL) {
        perror("Не удалось открыть входной файл");
        return 1;
    }
    if (mode == MODE_COMPACT)
        puts("Строка | X (бар) | Q (усл. ед.) | CONTROL | STATE");

    while (fgets(line, sizeof line, input) != NULL) {
        size_t len = strlen(line);
        int has_newline = len > 0 && line[len - 1] == '\n';

        ++line_no;
        if (!has_newline && !feof(input)) {
            int ch = fgetc(input);
            if (ch != EOF) {
                while (ch != '\n' && ch != EOF) ch = fgetc(input);
                ++stats.rejected;
                fprintf(stderr, "Строка %lu: запись слишком длинная; пропущена.\n", line_no);
                continue;
            }
        }
        process_line(line, line_no, low, high, mode, &stats);
    }

    if (ferror(input)) {
        perror("Ошибка чтения входного потока");
        if (must_close) fclose(input);
        return 1;
    }
    if (must_close && fclose(input) != 0) {
        perror("Ошибка закрытия файла");
        return 1;
    }
    if (stats.processed + stats.rejected == 0) {
        fprintf(stderr, "Вход пуст или содержит только пустые строки/комментарии.\n");
        return 1;
    }
    print_summary(&stats);
    return stats.rejected ? 2 : 0;
}
