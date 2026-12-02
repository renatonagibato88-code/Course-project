#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>

#include "functions.h"

#define LINE_SIZE 256

typedef enum { MODE_DETAILED, MODE_COMPACT } OutputMode;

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
    if (*end == '#') return 0;
    if (*end != '\0') return 0;

    *x = value;
    return (value < 0.5 || value > 5.0) ? -1 : 1;
}

static void usage(const char *program)
{
    printf("Интерактивный режим: %s\n", program);
    printf("Режим файла: %s --file FILE [--mode detailed|compact]\n", program);
    printf("В файле указывается одно значение давления X (бар) на строку.\n");
}

static int process_file(const char *path, OutputMode mode)
{
    FILE *input;
    char line[LINE_SIZE];
    unsigned long line_no = 0, processed = 0, rejected = 0, skipped = 0;
    double x, q;
    int status, long_line;

    input = fopen(path, "r");
    if (input == NULL) {
        perror("Не удалось открыть входной файл");
        return 1;
    }

    printf("Потоковая обработка файла: %s\n", path);
    if (mode == MODE_COMPACT)
        printf("Строка | X (бар) | Q (усл. ед.) | CONTROL | STATE\n");

    while (fgets(line, sizeof line, input) != NULL) {
        size_t len;
        ++line_no;
        len = strlen(line);
        long_line = len > 0 && line[len - 1] != '\n' && !feof(input);
        if (long_line) {
            int ch;
            while ((ch = fgetc(input)) != '\n' && ch != EOF) { }
            ++rejected;
            fprintf(stderr, "Строка %lu: запись слишком длинная; пропущена.\n", line_no);
            continue;
        }

        status = parse_line(line, &x);
        if (status == 2) { ++skipped; continue; }
        if (status == 0) {
            ++rejected;
            fprintf(stderr, "Строка %lu: некорректная запись; ожидалось одно конечное число.\n", line_no);
            continue;
        }
        if (status == -1) {
            ++rejected;
            fprintf(stderr, "Строка %lu: X=%.6g вне диапазона [0.5; 5.0] бар.\n", line_no, x);
            continue;
        }

        q = calculate_q(x);
        ++processed;
        if (mode == MODE_DETAILED) {
            printf("Измерение %lu (строка %lu): X=%.3f бар, Q=%.2f усл. ед., CONTROL=%d, STATE=%s\n",
                   processed, line_no, x, q, control(x),
                   control(x) ? "ШТАТНЫЙ" : "ОТКЛОНЕНИЕ");
        } else {
            printf("%6lu | %6.3f | %11.2f | %7d | %s\n", line_no, x, q,
                   control(x), control(x) ? "ШТАТНЫЙ" : "ОТКЛОНЕНИЕ");
        }
    }

    if (ferror(input)) {
        perror("Ошибка чтения файла");
        fclose(input);
        return 1;
    }
    if (fclose(input) != 0) {
        perror("Ошибка закрытия файла");
        return 1;
    }
    if (processed + rejected == 0) {
        fprintf(stderr, "Входной файл пуст или содержит только пустые строки/комментарии.\n");
        return 1;
    }

    printf("Итог: обработано=%lu, отклонено=%lu, пропущено=%lu\n",
           processed, rejected, skipped);
    return rejected ? 2 : 0;
}

int main(int argc, char **argv)
{
    double x, q;
    int is_nominal, input_status;
    const char *path = NULL;
    OutputMode mode = MODE_DETAILED;
    int i;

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
            else {
                fprintf(stderr, "Неизвестный режим вывода: %s\n", argv[i]);
                return 2;
            }
        } else {
            fprintf(stderr, "Неизвестный аргумент: %s\n", argv[i]);
            usage(argv[0]);
            return 2;
        }
    }

    if (path != NULL) return process_file(path, mode);

    printf("Программа мониторинга реактора: расчёт технологической величины Q\n");
    printf("по показаниям датчика давления X.\n\n");
    printf("Введите давление X в диапазоне от 0.5 до 5.0 бар: ");

    input_status = read_input(&x);

    if (input_status == 0) {
        printf("\nОшибка: введено некорректное значение давления.\n");
        return 1;
    }
    if (input_status == -1) {
        printf("\nАВАРИЯ: давление должно находиться в диапазоне [0.5; 5.0] бар.\n");
        printf("Вычисление Q не выполняется.\n");
        return 1;
    }

    q = calculate_q(x);
    is_nominal = control(x);

    printf("\nВычислено значение Q = %.2f усл. ед.\n", q);

    if (is_nominal) {
        printf("CONTROL = 1. STATE: штатный режим работы реактора.\n");
    } else {
        printf("CONTROL = 0. STATE: отклонение от штатного режима.\n");
    }

    return 0;
}

/* Считывает X, проверяет корректность и допустимый диапазон. */
int read_input(double *x)
{
    if (x == NULL || scanf("%lf", x) != 1) {
        return 0;
    }

    if (!isfinite(*x)) {
        return 0;
    }

    if (*x < 0.5 || *x > 5.0) {
        return -1;
    }

    return 1;
}

double calculate_q(double x)
{
    if (x < 1.5) {
        return (x - 1.5) * (x - 1.5) + 8.0;
    }

    if (x <= 3.5) {
        return 2.0 * sqrt(x - 0.5) + 42.0;
    }

    return 3.0 * (x - 3.5) + 60.0;
}

int control(double x)
{
    return (x >= 1.5 && x <= 3.5) ? 1 : 0;
}
