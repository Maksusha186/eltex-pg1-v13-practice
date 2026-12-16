const char op_name[] = "Возведение в квадрат (^2)";
const int op_arity = 1;

int op_func(double a, double *result)
{
    *result = a * a;
    return 0;
}
