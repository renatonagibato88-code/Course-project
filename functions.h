#ifndef FUNCTIONS_H
#define FUNCTIONS_H

typedef enum {
    INPUT_OUT_OF_RANGE = -1,
    INPUT_ERROR = 0,
    INPUT_OK = 1
} InputStatus;

typedef enum {
    STATE_NOMINAL = 0,
    STATE_DEVIATION = 1
} ProcessState;

InputStatus read_input(double *x);
double calculate_q(double x);
ProcessState control(double x, double low, double high);

#endif
