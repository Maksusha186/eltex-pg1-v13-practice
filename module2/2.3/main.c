#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include "calc.h"

#ifdef _WIN32
#include <windows.h>
#endif

void show_menu(void);
int read_line(char* buf, size_t size);
int read_choice(int* out);
int read_one_number(double* a);
int read_two_numbers(double* a, double* b);
void run_binary(const BinaryOperation* op);
void run_unary(const UnaryOperation* op);
void print_result(double result);

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    int choice = -1;
    int total = (int)(binary_count + unary_count);
    while (choice != 0) {
        show_menu();
        if (!read_choice(&choice)) {
            if (feof(stdin)) {
                break;
            }
            printf("Ошибка: неверный выбор\n\n");
            choice = -1;
            continue;
        }
        if (choice >= 1 && choice <= (int)binary_count) {
            run_binary(&binary_operations[choice - 1]);
        }
        else if (choice > (int)binary_count && choice <= total) {
            run_unary(&unary_operations[choice - (int)binary_count - 1]);
        }
        else if (choice != 0) {
            printf("Ошибка: неверный выбор\n");
        }
        printf("\n");
    }
    return 0;
}

void run_binary(const BinaryOperation* op) {
    double a, b;
    if (!read_two_numbers(&a, &b)) {
        printf("Ошибка: введите два числа через пробел\n");
        return;
    }
    print_result(op->func(a, b));
}

void run_unary(const UnaryOperation* op) {
    double a;
    if (!read_one_number(&a)) {
        printf("Ошибка: введите одно число\n");
        return;
    }
    print_result(op->func(a));
}

void print_result(double result) {
    if (isnan(result)) {
        printf("Ошибка: недопустимая операция (деление на ноль или корень из отрицательного числа)\n");
    }
    else {
        printf("Результат: %.10g\n", result);
    }
}

int read_line(char* buf, size_t size) {
    if (!fgets(buf, (int)size, stdin)) {
        buf[0] = '\0';
        return 0;
    }
    size_t len = strcspn(buf, "\r\n");
    if (buf[len] == '\0') {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF)
            ;
    }
    buf[len] = '\0';
    return 1;
}

int read_choice(int* out) {
    char buf[32];
    char* end;
    if (!read_line(buf, sizeof(buf))) {
        return 0;
    }
    long v = strtol(buf, &end, 10);
    if (end == buf || *end != '\0') {
        return 0;
    }
    *out = (int)v;
    return 1;
}

int read_one_number(double* a) {
    char buf[128];
    char* end;
    printf("Введите число: ");
    if (!read_line(buf, sizeof(buf))) {
        return 0;
    }
    *a = strtod(buf, &end);
    if (end == buf) {
        return 0;
    }
    while (isspace((unsigned char)*end)) {
        end++;
    }
    return *end == '\0';
}

int read_two_numbers(double* a, double* b) {
    char buf[128];
    char* end;
    char* p;
    printf("Введите два числа через пробел: ");
    if (!read_line(buf, sizeof(buf))) {
        return 0;
    }
    *a = strtod(buf, &end);
    if (end == buf) {
        return 0;
    }
    p = end;
    *b = strtod(p, &end);
    if (end == p) {
        return 0;
    }
    while (isspace((unsigned char)*end)) {
        end++;
    }
    return *end == '\0';
}

void show_menu(void) {
    size_t i;
    printf("Выберите операцию:\n");
    for (i = 0; i < binary_count; i++) {
        printf("%zu. %s\n", i + 1, binary_operations[i].name);
    }
    for (i = 0; i < unary_count; i++) {
        printf("%zu. %s\n", binary_count + i + 1, unary_operations[i].name);
    }
    printf("0. Выход\n");
    printf("Ваш выбор: ");
}
