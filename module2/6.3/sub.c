const char op_name[] = "Вычитание (-)";
const int op_arity = 2;

int op_func(double a, double b, double *result)
{
    *result = a - b;
    return 0;
}
