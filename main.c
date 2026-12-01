#include <stdio.h>
#include <math.h>

#include "functions.h"

int main(void)
{
    double x, q;
    int is_nominal, input_status;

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

/* Вычисляет Q по соответствующей ветви кусочной функции. */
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

/* Возвращает 1 для штатного диапазона давления и 0 в остальных случаях. */
int control(double x)
{
    return (x >= 1.5 && x <= 3.5) ? 1 : 0;
}
