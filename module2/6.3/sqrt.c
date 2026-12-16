#include <math.h>

const char op_name[] = "Квадратный корень (sqrt)";
const int op_arity = 1;

int op_func(double a, double *result)
{
    if (a < 0.0) {
        return -1;
    }
    *result = sqrt(a);
    return 0;
}
