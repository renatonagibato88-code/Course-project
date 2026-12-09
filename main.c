#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>

#include "functions.h"

#define LINE_SIZE 256

typedef enum { MODE_DETAILED, MODE_COMPACT } OutputMode;
typedef enum { PARSE_VALID, PARSE_INVALID, PARSE_OUT_OF_RANGE, PARSE_SKIP } ParseStatus;

typedef struct {
    unsigned long processed;
    unsigned long rejected;
    unsigned long skipped;
    double sum_q;
    double min_q;
    double max_q;
} Statistics;

static void print_usage(const char *program);
static void print_menu(void);
static int run_interactive(double low, double high);
static int run_menu(double *low, double *high);
static FILE *open_input(const char *path, int *must_close);
static ParseStatus parse_line(const char *line, double *x);
static void process_line(const char *line, unsigned long line_no,
                         double low, double high, OutputMode mode,
                         Statistics *stats);
static int process_file(const char *path, double low, double high, OutputMode mode);
static void print_summary(const Statistics *stats);
static int read_number(const char *prompt, double *value);

/* Печатает подсказку по аргументам командной строки. */
static void print_usage(const char *program)
{
    printf("Использование: %s [--file FILE|-] [--mode detailed|compact] [--low N] [--high N]\n", program);
    printf("Без аргументов запускается главное меню. FILE='-' или отсутствие пути означает stdin.\n");
}

/* Выводит главное меню в stdout. */
static void print_menu(void)
{
    puts("\n=== ГЛАВНОЕ МЕНЮ ===");
    puts("1. Интерактивный ввод одного значения");
    puts("2. Обработка файла (или stdin)");
    puts("3. Настройка параметров контроля");
    puts("4. Выход");
    printf("Выберите пункт: ");
}

/* Читает одну строку и преобразует её в конечное число. */
static int read_number(const char *prompt, double *value)
{
    char buffer[LINE_SIZE], *end, *start;
    if (prompt != NULL) printf("%s", prompt);
    if (fgets(buffer, sizeof buffer, stdin) == NULL) return 0;
    start = buffer;
    while (isspace((unsigned char)*start)) ++start;
    errno = 0;
    *value = strtod(start, &end);
    if (start == end || errno == ERANGE || !isfinite(*value)) return 0;
    while (isspace((unsigned char)*end)) ++end;
    return *end == '\0';
}

/* Выполняет интерактивный расчёт одного измерения. */
static int run_interactive(double low, double high)
{
    double x, q;
    ProcessState state;
    InputStatus status;
    printf("Введите давление X в диапазоне [0.5; 5.0] бар: ");
    status = read_input(&x);
    if (status == INPUT_ERROR) {
        fprintf(stderr, "Ошибка: некорректный ввод.\n");
        return 1;
    }
    if (status == INPUT_OUT_OF_RANGE) {
        fprintf(stderr, "АВАРИЯ: давление вне допустимого диапазона [0.5; 5.0] бар.\n");
        return 1;
    }
    q = calculate_q(x);
    state = control(x, low, high);
    printf("Q = %.2f усл. ед.\nCONTROL = %d; STATE = %s\n",
           q, state == STATE_NOMINAL,
           state == STATE_NOMINAL ? "ШТАТНЫЙ" : "ОТКЛОНЕНИЕ");
    return 0;
}

/* Открывает файл или возвращает stdin для пустого пути и символа '-'. */
static FILE *open_input(const char *path, int *must_close)
{
    if (path == NULL || strcmp(path, "-") == 0) {
        *must_close = 0;
        return stdin;
    }
    *must_close = 1;
    return fopen(path, "r");
}

/* Разбирает строку: пустая/комментарий, число, ошибка или выход за диапазон датчика. */
static ParseStatus parse_line(const char *line, double *x)
{
    char *end;
    double value;
    while (isspace((unsigned char)*line)) ++line;
    if (*line == '\0' || *line == '#') return PARSE_SKIP;
    errno = 0;
    value = strtod(line, &end);
    if (line == end || errno == ERANGE || !isfinite(value)) return PARSE_INVALID;
    while (isspace((unsigned char)*end)) ++end;
    if (*end != '\0') return PARSE_INVALID;
    *x = value;
    if (value < 0.5 || value > 5.0) return PARSE_OUT_OF_RANGE;
    return PARSE_VALID;
}

/* Обрабатывает одну строку, выводит результат и обновляет статистику Q. */
static void process_line(const char *line, unsigned long line_no,
                         double low, double high, OutputMode mode,
                         Statistics *stats)
{
    double x, q;
    ProcessState state;
    ParseStatus parsed = parse_line(line, &x);
    if (parsed == PARSE_SKIP) { ++stats->skipped; return; }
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

    if (state == STATE_DEVIATION && mode == MODE_COMPACT) {
        /* Compact mode prints every valid row; filtering is a separate option. */
    }
    if (mode == MODE_COMPACT)
        printf("%6lu | %6.3f | %11.2f | %7d | %s\n", line_no, x, q,
               state == STATE_NOMINAL, state == STATE_NOMINAL ? "ШТАТНЫЙ" : "ОТКЛОНЕНИЕ");
    else
        printf("Строка %lu: X=%.3f бар, Q=%.2f усл. ед., CONTROL=%d, STATE=%s\n",
               line_no, x, q, state == STATE_NOMINAL,
               state == STATE_NOMINAL ? "ШТАТНЫЙ" : "ОТКЛОНЕНИЕ");
}

/* Печатает сводку количества, среднего, минимального и максимального Q. */
static void print_summary(const Statistics *stats)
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

/* Потоково обрабатывает файл или stdin; stdin никогда не закрывает. */
static int process_file(const char *path, double low, double high, OutputMode mode)
{
    FILE *input;
    char line[LINE_SIZE];
    unsigned long line_no = 0;
    int must_close, long_line;
    Statistics stats = {0, 0, 0, 0.0, 0.0, 0.0};

    input = open_input(path, &must_close);
    if (input == NULL) {
        perror("Не удалось открыть входной файл");
        return 1;
    }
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
            ++stats.rejected;
            fprintf(stderr, "Строка %lu: запись слишком длинная; пропущена.\n", line_no);
            continue;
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

/* Обрабатывает выбор пользователя в главном меню до команды выхода. */
static int run_menu(double *low, double *high)
{
    char choice[LINE_SIZE], path[LINE_SIZE];
    double new_low, new_high;
    int result;
    for (;;) {
        print_menu();
        if (fgets(choice, sizeof choice, stdin) == NULL) return 0;
        switch (choice[0]) {
        case '1':
            result = run_interactive(*low, *high);
            (void)result;
            break;
        case '2':
            printf("Путь к файлу (пусто или '-' — читать stdin): ");
            if (fgets(path, sizeof path, stdin) == NULL) return 0;
            path[strcspn(path, "\r\n")] = '\0';
            result = process_file(path[0] == '\0' ? NULL : path,
                                  *low, *high, MODE_DETAILED);
            (void)result;
            break;
        case '3':
            printf("Текущие границы штатного режима: low=%.3f, high=%.3f\n", *low, *high);
            if (!read_number("Новая нижняя граница: ", &new_low) ||
                !read_number("Новая верхняя граница: ", &new_high) ||
                new_low < 0.5 || new_high > 5.0 || new_low > new_high) {
                fprintf(stderr, "Ошибка: требуется 0.5 <= low <= high <= 5.0.\n");
            } else {
                *low = new_low;
                *high = new_high;
                puts("Параметры контроля обновлены.");
            }
            break;
        case '4':
            puts("Завершение программы.");
            return 0;
        default:
            fprintf(stderr, "Неизвестный пункт меню. Выберите 1–4.\n");
        }
    }
}

/* Точка входа: разбирает аргументы или запускает главное меню. */
int main(int argc, char **argv)
{
    const char *path = NULL;
    OutputMode mode = MODE_DETAILED;
    double low = 1.5, high = 3.5, value;
    int i, file_mode = 0;

    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            print_usage(argv[0]);
            return 0;
        } else if (!strcmp(argv[i], "--file") || !strcmp(argv[i], "-f")) {
            file_mode = 1;
            if (++i >= argc) { print_usage(argv[0]); return 2; }
            path = argv[i];
        } else if (!strcmp(argv[i], "--mode")) {
            if (++i >= argc) { print_usage(argv[0]); return 2; }
            if (!strcmp(argv[i], "detailed")) mode = MODE_DETAILED;
            else if (!strcmp(argv[i], "compact")) mode = MODE_COMPACT;
            else { fprintf(stderr, "Неизвестный режим: %s\n", argv[i]); return 2; }
        } else if (!strcmp(argv[i], "--low") || !strcmp(argv[i], "--high")) {
            int is_low = !strcmp(argv[i], "--low");
            if (++i >= argc) { print_usage(argv[0]); return 2; }
            {
                char *end;
                errno = 0;
                value = strtod(argv[i], &end);
                if (argv[i] == end || *end != '\0' || errno == ERANGE || !isfinite(value)) {
                    fprintf(stderr, "Некорректное числовое значение: %s\\n", argv[i]);
                    return 2;
                }
            }
            if (is_low) low = value; else high = value;
        } else {
            fprintf(stderr, "Неизвестный аргумент: %s\n", argv[i]);
            print_usage(argv[0]);
            return 2;
        }
    }
    if (low < 0.5 || high > 5.0 || low > high) {
        fprintf(stderr, "Границы должны удовлетворять 0.5 <= low <= high <= 5.0.\n");
        return 2;
    }
    if (file_mode) return process_file(path, low, high, mode);
    if (argc > 1) return run_interactive(low, high);
    return run_menu(&low, &high);
}

/* Считывает давление и возвращает типизированный статус ввода. */
InputStatus read_input(double *x)
{
    char buffer[LINE_SIZE], *end, *start;
    if (x == NULL || fgets(buffer, sizeof buffer, stdin) == NULL)
        return INPUT_ERROR;
    start = buffer;
    while (isspace((unsigned char)*start)) ++start;
    errno = 0;
    *x = strtod(start, &end);
    if (start == end || errno == ERANGE || !isfinite(*x))
        return INPUT_ERROR;
    while (isspace((unsigned char)*end)) ++end;
    if (*end != '\\0')
        return INPUT_ERROR;
    if (*x < 0.5 || *x > 5.0)
        return INPUT_OUT_OF_RANGE;
    return INPUT_OK;
}

/* Вычисляет Q по заданной кусочной зависимости от давления X. */
double calculate_q(double x)
{
    if (x < 1.5) return (x - 1.5) * (x - 1.5) + 8.0;
    if (x <= 3.5) return 2.0 * sqrt(x - 0.5) + 42.0;
    return 3.0 * (x - 3.5) + 60.0;
}

/* Возвращает состояние процесса относительно переданных границ low/high. */
ProcessState control(double x, double low, double high)
{
    return (x >= low && x <= high) ? STATE_NOMINAL : STATE_DEVIATION;
}
