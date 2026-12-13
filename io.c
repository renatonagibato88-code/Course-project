#include "io.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define INPUT_LINE_SIZE 256

/* Reads one line and converts it to a finite number; reports EOF separately. */
InputStatus read_input(double *value, const char *prompt)
{
    char line[INPUT_LINE_SIZE];
    char *start, *end;

    if (value == NULL) return INPUT_ERROR;
    if (prompt != NULL) {
        fputs(prompt, stdout);
        fflush(stdout);
    }
    if (fgets(line, sizeof line, stdin) == NULL)
        return feof(stdin) ? INPUT_EOF : INPUT_ERROR;

    start = line;
    while (isspace((unsigned char)*start)) ++start;
    errno = 0;
    *value = strtod(start, &end);
    if (start == end || errno == ERANGE || !isfinite(*value))
        return INPUT_ERROR;
    while (isspace((unsigned char)*end)) ++end;
    if (*end != '\0') return INPUT_ERROR;
    if (*value < 0.5 || *value > 5.0) return INPUT_OUT_OF_RANGE;
    return INPUT_OK;
}

/* Parses a data line; blank lines and lines beginning with # are skipped. */
ParseStatus parse_line(const char *line, double *x)
{
    char *end;
    double value;

    if (line == NULL || x == NULL) return PARSE_INVALID;
    while (isspace((unsigned char)*line)) ++line;
    if (*line == '\0' || *line == '#') return PARSE_SKIP;

    errno = 0;
    value = strtod(line, &end);
    if (line == end || errno == ERANGE || !isfinite(value))
        return PARSE_INVALID;
    while (isspace((unsigned char)*end)) ++end;
    if (*end != '\0') return PARSE_INVALID;

    *x = value;
    if (value < 0.5 || value > 5.0) return PARSE_OUT_OF_RANGE;
    return PARSE_VALID;
}

/* Returns stdin for NULL or "-", otherwise opens the requested file. */
FILE *open_input(const char *path, int *must_close)
{
    if (must_close == NULL) return NULL;
    if (path == NULL || strcmp(path, "-") == 0) {
        *must_close = 0;
        return stdin;
    }
    *must_close = 1;
    return fopen(path, "r");
}

/* Prints record counters and count, mean, minimum and maximum of Q. */
void print_summary(const Statistics *stats)
{
    printf("\nИтог: обработано=%lu, отклонено=%lu, пропущено=%lu\n",
           stats->processed, stats->rejected, stats->skipped);
    if (stats->processed == 0) {
        puts("Статистика Q недоступна: нет корректных измерений.");
        return;
    }
    printf("Статистика Q: количество=%lu, среднее=%.2f, min=%.2f, max=%.2f\n",
           stats->processed, stats->sum_q / stats->processed,
           stats->min_q, stats->max_q);
}

/* Displays the four available actions in the main menu. */
void print_menu(void)
{
    puts("\n=== ГЛАВНОЕ МЕНЮ ===");
    puts("1. Интерактивный ввод одного значения");
    puts("2. Обработка файла (или stdin)");
    puts("3. Настройка параметров контроля");
    puts("4. Выход");
    fputs("Выберите пункт: ", stdout);
    fflush(stdout);
}
