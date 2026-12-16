#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "calc.h"
#ifdef _WIN32
#include <windows.h>
#endif
void show_menu();
int read_line(char* buf, size_t size);
int read_choice(int* out);
int read_two_numbers(double* a, double* b);
int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    int choice = -1;
    double num1, num2;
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
        switch (choice) {
        case 1:
            if (!read_two_numbers(&num1, &num2)) {
                printf("Ошибка: введите два числа через пробел\n");
                break;
            }
            printf("Результат: %.10g + %.10g = %.10g\n", num1, num2, add(num1, num2));
            break;
        case 2:
            if (!read_two_numbers(&num1, &num2)) {
                printf("Ошибка: введите два числа через пробел\n");
                break;
            }
            printf("Результат: %.10g - %.10g = %.10g\n", num1, num2, subtract(num1, num2));
            break;
        case 3:
            if (!read_two_numbers(&num1, &num2)) {
                printf("Ошибка: введите два числа через пробел\n");
                break;
            }
            printf("Результат: %.10g * %.10g = %.10g\n", num1, num2, multiply(num1, num2));
            break;
        case 4:
            if (!read_two_numbers(&num1, &num2)) {
                printf("Ошибка: введите два числа через пробел\n");
                break;
            }
            if (num2 == 0) {
                printf("Ошибка: деление на ноль\n");
            }
            else {
                printf("Результат: %.10g / %.10g = %.10g\n", num1, num2, divide(num1, num2));
            }
            break;
        case 0:
            break;
        default:
            printf("Ошибка: неверный выбор\n");
            break;
        }
        printf("\n");
    }
    return 0;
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
void show_menu() {
    printf("Выберите операцию:\n");
    printf("1. Сложение (+)\n");
    printf("2. Вычитание (-)\n");
    printf("3. Умножение (*)\n");
    printf("4. Деление (/)\n");
    printf("0. Выход\n");
    printf("Ваш выбор: ");
}