const char op_name[] = "Деление (/)";
const int op_arity = 2;

int op_func(double a, double b, double *result)
{
    if (b == 0.0) {
        return -1;
    }
    *result = a / b;
    return 0;
}
