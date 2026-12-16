#ifndef CALC_H
#define CALC_H

#include <stddef.h>
#include <math.h>

typedef double (*binary_func)(double, double);
typedef double (*unary_func)(double);

typedef struct {
    const char *name;
    binary_func func;
} BinaryOperation;

typedef struct {
    const char *name;
    unary_func func;
} UnaryOperation;

double add(double a, double b);
double subtract(double a, double b);
double multiply(double a, double b);
double divide(double a, double b);
double square(double a);

extern const BinaryOperation binary_operations[];
extern const size_t binary_count;
extern const UnaryOperation unary_operations[];
extern const size_t unary_count;

#endif
