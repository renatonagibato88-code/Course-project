#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>
#include <math.h>
#include <string.h>

#include "functions.h"

int main(void)
{
    char input[128];
    double x;
    double q;
    int is_nominal;
    int ch;

    printf("Курсовой проект. Вариант 10 — мониторинг давления на выходе реактора.\n");
    printf("Введите давление X в диапазоне от 0.5 до 5.0 бар: ");

    if (fgets(input, sizeof(input), stdin) == NULL) {
        printf("Ошибка: не удалось прочитать входные данные.\n");
        return 1;
    }

    /* Не принимаем обрезанную из-за переполнения буфера строку. */
    if (strchr(input, '\n') == NULL && !feof(stdin)) {
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* Очистка остатка слишком длинной строки. */
        }
        printf("Ошибка: введённая строка слишком длинная.\n");
        return 1;
    }

    if (!read_input(input, &x)) {
        printf("Ошибка: необходимо ввести одно конечное числовое значение.\n");
        return 1;
    }

    if (x < 0.5 || x > 5.0) {
        printf("АВАРИЯ: давление %.2f бар вне допустимого диапазона [0.5; 5.0].\n", x);
        printf("Вычисление Q заблокировано: показания датчика недостоверны.\n");
        return 1;
    }

    q = calculateQ(x);
    is_nominal = control(x);

    printf("Вычислено значение Q = %.2f усл. ед.\n", q);

    if (is_nominal) {
        printf("CONTROL = 1. STATE: штатный режим работы реактора.\n");
    } else {
        printf("CONTROL = 0. STATE: отклонение от штатного режима.\n");
    }

    return 0;
}

/*
 * Преобразует переданную строку в double.
 * Ввод строки и сообщения пользователю находятся в main().
 */
int read_input(const char *input, double *x)
{
    char *end;
    double value;

    if (input == NULL || x == NULL) {
        return 0;
    }

    errno = 0;
    value = strtod(input, &end);

    if (input == end || errno == ERANGE || !isfinite(value)) {
        return 0;
    }

    while (isspace((unsigned char)*end)) {
        ++end;
    }

    if (*end != '\0') {
        return 0;
    }

    *x = value;
    return 1;
}

/* Вычисляет Q по соответствующей ветви кусочной функции. */
double calculateQ(double x)
{
    if (x < 1.5) {
        return (x - 1.5) * (x - 1.5) + 8.0;
    }

    if (x <= 3.5) {
        return 2.0 * sqrt(x - 0.5) + 42.0;
    }

    return 3.0 * (x - 3.5) + 60.0;
}

/* Возвращает 1 для штатного диапазона давления и 0 в остальных случаях. */
int control(double x)
{
    return (x >= 1.5 && x <= 3.5) ? 1 : 0;
}
