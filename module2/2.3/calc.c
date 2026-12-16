#include "calc.h"

double add(double a, double b) {
    return a + b;
}

double subtract(double a, double b) {
    return a - b;
}

double multiply(double a, double b) {
    return a * b;
}

double divide(double a, double b) {
    if (b == 0) {
        return NAN;
    }
    return a / b;
}

double square(double a) {
    return a * a;
}

const BinaryOperation binary_operations[] = {
    { "Сложение (+)", add },
    { "Вычитание (-)", subtract },
    { "Умножение (*)", multiply },
    { "Деление (/)", divide }
};

const size_t binary_count = sizeof(binary_operations) / sizeof(binary_operations[0]);

const UnaryOperation unary_operations[] = {
    { "Квадратный корень (sqrt)", sqrt },
    { "Возведение в квадрат (^2)", square },
    { "Синус (sin, радианы)", sin },
    { "Косинус (cos, радианы)", cos }
};

const size_t unary_count = sizeof(unary_operations) / sizeof(unary_operations[0]);
