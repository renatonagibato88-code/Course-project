#ifndef FUNCTIONS_H
#define FUNCTIONS_H

/*
 * Разбор строки с числом X.
 * Возвращает 1 при успешном разборе и записывает X через указатель;
 * возвращает 0 при пустом, некорректном или не конечном значении.
 * Функция не выполняет ввод-вывод.
 */
int read_input(const char *input, double *x);

double calculateQ(double x);
int control(double x);

#endif
