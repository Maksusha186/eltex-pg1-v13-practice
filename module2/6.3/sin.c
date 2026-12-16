#include <math.h>

const char op_name[] = "Синус (sin, радианы)";
const int op_arity = 1;

int op_func(double a, double *result)
{
    *result = sin(a);
    return 0;
}
