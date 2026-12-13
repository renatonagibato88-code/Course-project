#include "io.h"
#include "process.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *program)
{
    printf("Использование: %s [--file FILE|-] [--mode detailed|compact] [--low N] [--high N]\n", program);
    puts("Без аргументов запускается главное меню. FILE='-' или отсутствие пути означает stdin.");
}

static int parse_argument_number(const char *text, double *value)
{
    char *end;
    errno = 0;
    *value = strtod(text, &end);
    return text != end && *end == '\0' && errno != ERANGE && isfinite(*value);
}

/* Runs the interactive menu; numeric values are read by the shared read_input(). */
static int run_menu(double *low, double *high)
{
    double choice, x, new_low, new_high;
    char path[512];
    InputStatus status;
    int result;

    for (;;) {
        print_menu();
        status = read_input(&choice, NULL);
        if (status == INPUT_EOF) return 0;
        if (status != INPUT_OK || choice != (int)choice) {
            fprintf(stderr, "Ошибка: выберите целый пункт меню от 1 до 4.\n");
            continue;
        }

        switch ((int)choice) {
        case 1:
            status = read_input(&x, "Введите давление X в диапазоне [0.5; 5.0] бар: ");
            if (status == INPUT_EOF) return 0;
            if (status == INPUT_ERROR) {
                fprintf(stderr, "Ошибка: некорректный ввод.\n");
            } else if (status == INPUT_OUT_OF_RANGE) {
                fprintf(stderr, "АВАРИЯ: давление вне допустимого диапазона [0.5; 5.0] бар.\n");
            } else {
                ProcessState state = control(x, *low, *high);
                printf("Q = %.2f усл. ед.\nCONTROL = %d; STATE = %s\n",
                       calculate_q(x), state == STATE_NOMINAL,
                       state == STATE_NOMINAL ? "ШТАТНЫЙ" : "ОТКЛОНЕНИЕ");
            }
            break;
        case 2:
            fputs("Путь к файлу (пусто или '-' — читать stdin): ", stdout);
            fflush(stdout);
            if (fgets(path, sizeof path, stdin) == NULL) return 0;
            path[strcspn(path, "\r\n")] = '\0';
            result = process_file(path[0] == '\0' ? NULL : path, *low, *high, MODE_DETAILED);
            printf("Код завершения обработки: %d\n", result);
            break;
        case 3:
            printf("Текущие границы штатного режима: low=%.3f, high=%.3f\n", *low, *high);
            status = read_input(&new_low, "Новая нижняя граница [0.5; 5.0]: ");
            if (status != INPUT_OK) {
                fprintf(stderr, "Ошибка: некорректная нижняя граница.\n");
                break;
            }
            status = read_input(&new_high, "Новая верхняя граница [0.5; 5.0]: ");
            if (status != INPUT_OK || new_low > new_high) {
                fprintf(stderr, "Ошибка: требуется 0.5 <= low <= high <= 5.0.\n");
            } else {
                *low = new_low;
                *high = new_high;
                puts("Параметры контроля обновлены.");
            }
            break;
        case 4:
            puts("Завершение программы.");
            return 0;
        default:
            fprintf(stderr, "Неизвестный пункт меню. Выберите 1–4.\n");
        }
    }
}

int main(int argc, char **argv)
{
    const char *path = NULL;
    OutputMode mode = MODE_DETAILED;
    double low = 1.5, high = 3.5, value;
    int file_mode = 0, i;

    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            print_usage(argv[0]);
            return 0;
        } else if (!strcmp(argv[i], "--file") || !strcmp(argv[i], "-f")) {
            file_mode = 1;
            path = (i + 1 < argc && strncmp(argv[i + 1], "--", 2) != 0)
                   ? argv[++i] : NULL;
        } else if (!strcmp(argv[i], "--mode")) {
            if (++i >= argc) { print_usage(argv[0]); return 2; }
            if (!strcmp(argv[i], "detailed")) mode = MODE_DETAILED;
            else if (!strcmp(argv[i], "compact")) mode = MODE_COMPACT;
            else { fprintf(stderr, "Неизвестный режим: %s\n", argv[i]); return 2; }
        } else if (!strcmp(argv[i], "--low") || !strcmp(argv[i], "--high")) {
            int is_low = !strcmp(argv[i], "--low");
            if (++i >= argc || !parse_argument_number(argv[i], &value)) {
                fprintf(stderr, "Ожидалось конечное число после %s.\n", argv[i - 1]);
                return 2;
            }
            if (is_low) low = value;
            else high = value;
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
    if (argc > 1) {
        double x;
        InputStatus status = read_input(&x, "Введите давление X в диапазоне [0.5; 5.0] бар: ");
        if (status != INPUT_OK) {
            fprintf(stderr, status == INPUT_OUT_OF_RANGE
                    ? "АВАРИЯ: давление вне диапазона [0.5; 5.0].\n"
                    : "Ошибка или конец ввода.\n");
            return 1;
        }
        printf("Q = %.2f усл. ед.\n", calculate_q(x));
        return 0;
    }
    return run_menu(&low, &high);
}
