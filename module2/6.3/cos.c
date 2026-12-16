#include <math.h>

const char op_name[] = "Косинус (cos, радианы)";
const int op_arity = 1;

int op_func(double a, double *result)
{
    *result = cos(a);
    return 0;
}
