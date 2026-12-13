#ifndef IO_H
#define IO_H

#include <stdio.h>

typedef enum {
    INPUT_OUT_OF_RANGE = -1,
    INPUT_ERROR = 0,
    INPUT_OK = 1,
    INPUT_EOF = 2
} InputStatus;

typedef enum {
    PARSE_VALID,
    PARSE_INVALID,
    PARSE_OUT_OF_RANGE,
    PARSE_SKIP
} ParseStatus;

typedef enum {
    MODE_DETAILED,
    MODE_COMPACT
} OutputMode;

typedef struct {
    unsigned long processed;
    unsigned long rejected;
    unsigned long skipped;
    double sum_q;
    double min_q;
    double max_q;
} Statistics;

/* Reads one numeric line, reusing the same parser for menu and measurements. */
InputStatus read_input(double *value, const char *prompt);
/* Parses a data line and classifies comments, invalid and out-of-range values. */
ParseStatus parse_line(const char *line, double *x);
/* Opens a named file or returns stdin for NULL and "-"; stdin is never owned. */
FILE *open_input(const char *path, int *must_close);
/* Prints accumulated counters and Q statistics. */
void print_summary(const Statistics *stats);
/* Prints the interactive menu to stdout. */
void print_menu(void);

#endif
