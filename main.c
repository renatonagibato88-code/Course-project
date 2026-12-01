#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>

#include "functions.h"

#define LINE_BUFFER_SIZE 256

typedef enum {
    OUTPUT_DETAILED,
    OUTPUT_COMPACT
} output_mode;

static int parse_measurement(const char *line, double *x);
static int process_file(const char *path, output_mode mode);
static void print_usage(const char *program_name);

int main(int argc, char *argv[])
{
    double x, q;
    int is_nominal, input_status;
    const char *input_path = NULL;
    output_mode mode = OUTPUT_DETAILED;
    int i;

    printf("Программа мониторинга реактора: расчёт технологической величины Q\n");
    printf("по показаниям датчика давления X.\n\n");

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--file") == 0 || strcmp(argv[i], "-f") == 0) {
            if (i + 1 >= argc || argv[i + 1][0] == '\0') {
                fprintf(stderr, "Ошибка: после %s необходимо указать путь к файлу.\n", argv[i]);
                print_usage(argv[0]);
                return 2;
            }
            input_path = argv[++i];
        } else if (strcmp(argv[i], "--mode") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Ошибка: после --mode укажите detailed или compact.\n");
                return 2;
            }
            ++i;
            if (strcmp(argv[i], "detailed") == 0) {
                mode = OUTPUT_DETAILED;
            } else if (strcmp(argv[i], "compact") == 0) {
                mode = OUTPUT_COMPACT;
            } else {
                fprintf(stderr, "Ошибка: неизвестный режим '%s'.\n", argv[i]);
                return 2;
            }
        } else {
            fprintf(stderr, "Ошибка: неизвестный аргумент '%s'.\n", argv[i]);
            print_usage(argv[0]);
            return 2;
        }
    }

    if (input_path != NULL) {
        return process_file(input_path, mode);
    }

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
    printf("\nX = %.3f бар; Q = %.2f усл. ед.; CONTROL = %d; STATE: %s.\n",
           x, q, is_nominal,
           is_nominal ? "штатный режим" : "отклонение от штатного режима");
    return 0;
}

/*
 * Формат записи: ровно одно конечное число в строке.
 * Возвращает 1 при корректной записи, 0 при ошибке формата,
 * -1 если число вне диапазона датчика.
 */
static int parse_measurement(const char *line, double *x)
{
    char *end;
    double value;

    if (line == NULL || x == NULL) {
        return 0;
    }

    while (isspace((unsigned char)*line)) {
        ++line;
    }
    if (*line == '\0' || *line == '#') {
        return 2; /* Пустая строка или комментарий. */
    }

    errno = 0;
    value = strtod(line, &end);
    if (line == end || errno == ERANGE || !isfinite(value)) {
        return 0;
    }

    while (isspace((unsigned char)*end)) {
        ++end;
    }
    if (*end != '\0' && *end != '\n' && *end != '\r' && *end != '#') {
        return 0;
    }

    if (*end == '#') {
        /* Комментарий после значения допустим только после пробела. */
        if (end > line && !isspace((unsigned char)end[-1])) {
            return 0;
        }
    }

    *x = value;
    if (value < 0.5 || value > 5.0) {
        return -1;
    }
    return 1;
}

static int process_file(const char *path, output_mode mode)
{
    FILE *file;
    char line[LINE_BUFFER_SIZE];
    unsigned long line_number = 0;
    unsigned long records = 0;
    unsigned long processed = 0;
    unsigned long rejected = 0;
    unsigned long skipped = 0;
    int status;
    double x, q;
    int is_nominal;

    file = fopen(path, "r");
    if (file == NULL) {
        perror("Ошибка открытия входного файла");
        return 1;
    }

    printf("Файл: %s\n", path);
    printf("Режим вывода: %s\n", mode == OUTPUT_DETAILED ? "detailed" : "compact");
    if (mode == OUTPUT_COMPACT) {
        printf("Строка | X (бар) | Q (усл. ед.) | CONTROL | STATE\n");
        printf("-------------------------------------------------\n");
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        size_t length;
        int ch;

        ++line_number;
        length = strlen(line);
        if (length > 0 && line[length - 1] != '\n' && !feof(file)) {
            while ((ch = fgetc(file)) != '\n' && ch != EOF) {
                /* Сбрасываем остаток слишком длинной записи. */
            }
            ++records;
            ++rejected;
            fprintf(stderr, "Строка %lu: ошибка — запись длиннее допустимых %d символов; пропуск.\n",
                    line_number, LINE_BUFFER_SIZE - 1);
            continue;
        }

        status = parse_measurement(line, &x);
        if (status == 2) {
            ++skipped;
            continue;
        }

        ++records;
        if (status == 0) {
            ++rejected;
            fprintf(stderr, "Строка %lu: ошибка формата; ожидается одно число X. Запись пропущена.\n",
                    line_number);
            continue;
        }
        if (status == -1) {
            ++rejected;
            fprintf(stderr, "Строка %lu: X = %.6g вне диапазона [0.5; 5.0] бар. Запись пропущена.\n",
                    line_number, x);
            continue;
        }

        q = calculate_q(x);
        is_nominal = control(x);
        ++processed;

        if (mode == OUTPUT_DETAILED) {
            printf("Измерение #%lu (строка %lu): X = %.3f бар\n",
                   processed, line_number, x);
            printf("  Q = %.2f усл. ед.\n", q);
            printf("  CONTROL = %d; STATE: %s.\n",
                   is_nominal,
                   is_nominal ? "штатный режим" : "отклонение от штатного режима");
        } else {
            printf("%6lu | %6.3f | %11.2f | %7d | %s\n",
                   line_number, x, q, is_nominal,
                   is_nominal ? "NORMAL" : "DEVIATION");
        }
    }

    if (ferror(file)) {
        perror("Ошибка чтения входного файла");
        fclose(file);
        return 1;
    }
    if (fclose(file) != 0) {
        perror("Ошибка закрытия входного файла");
        return 1;
    }

    if (records == 0) {
        fprintf(stderr, "Ошибка: файл пуст или содержит только пустые строки/комментарии.\n");
        return 1;
    }

    printf("\nИтоги обработки: записей данных — %lu; успешно обработано — %lu; отклонено — %lu; пустых строк/комментариев — %lu.\n",
           records, processed, rejected, skipped);

    return rejected == 0 ? 0 : 2;
}

static void print_usage(const char *program_name)
{
    printf("Использование:\n");
    printf("  %s                         интерактивный ввод одного X\n", program_name);
    printf("  %s --file FILE [--mode MODE] потоковая обработка файла\n", program_name);
    printf("\nПараметры:\n");
    printf("  -f, --file FILE   входной файл: одно измерение X в каждой строке\n");
    printf("      --mode MODE   detailed (по умолчанию) или compact\n");
    printf("  -h, --help        показать эту справку\n");
    printf("\nПустые строки и строки-комментарии, начинающиеся с #, пропускаются.\n");
}
