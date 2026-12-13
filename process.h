#ifndef PROCESS_H
#define PROCESS_H

#include "io.h"

typedef enum {
    STATE_NOMINAL = 0,
    STATE_DEVIATION = 1
} ProcessState;

/* Calculates Q using the piecewise model from the assignment. */
double calculate_q(double x);
/* Returns nominal state when x is within the inclusive low/high interval. */
ProcessState control(double x, double low, double high);
/* Processes one parsed record and updates statistics/output. */
void process_line(const char *line, unsigned long line_no,
                  double low, double high, OutputMode mode,
                  Statistics *stats);
/* Streams a file or stdin line-by-line and returns 0, 1 or 2 as documented. */
int process_file(const char *path, double low, double high, OutputMode mode);

#endif
