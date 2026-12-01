#ifndef FUNCTIONS_H
#define FUNCTIONS_H

/*
 * Считывает давление X из стандартного ввода.
 * Возвращает 1 при успехе, 0 при ошибке ввода,
 * -1 если значение не входит в допустимый диапазон [0.5; 5.0].
 */
int read_input(double *x);

double calculate_q(double x);
int control(double x);

#endif
