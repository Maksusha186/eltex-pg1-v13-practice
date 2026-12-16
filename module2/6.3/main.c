#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <dlfcn.h>
#include "plugin.h"

#define DEFAULT_DIR "plugins"

typedef struct {
    void *handle;
    const char *name;
    int arity;
    void *func;
} Operation;

static int read_line(char *buf, size_t size)
{
    size_t len;

    if (!fgets(buf, (int)size, stdin)) {
        buf[0] = '\0';
        return 0;
    }
    len = strcspn(buf, "\r\n");
    if (buf[len] == '\0') {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF)
            ;
    }
    buf[len] = '\0';
    return 1;
}

static int read_choice(int *out)
{
    char buf[32];
    char *end;
    long v;

    if (!read_line(buf, sizeof(buf))) {
        return 0;
    }
    v = strtol(buf, &end, 10);
    if (end == buf || *end != '\0') {
        return 0;
    }
    *out = (int)v;
    return 1;
}

static int read_one_number(double *a)
{
    char buf[128];
    char *end;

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

static int read_two_numbers(double *a, double *b)
{
    char buf[128];
    char *end;
    char *p;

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

static int load_operation(const char *path, Operation *op)
{
    void *handle = dlopen(path, RTLD_NOW);
    const char *name;
    const int *arity;
    void *func;

    if (handle == NULL) {
        return -1;
    }
    name = dlsym(handle, "op_name");
    arity = dlsym(handle, "op_arity");
    func = dlsym(handle, "op_func");
    if (name == NULL || arity == NULL || func == NULL || (*arity != 1 && *arity != 2)) {
        dlclose(handle);
        return -1;
    }
    op->handle = handle;
    op->name = name;
    op->arity = *arity;
    op->func = func;
    return 0;
}

static int has_so_suffix(const char *name)
{
    size_t len = strlen(name);

    return len > 3 && strcmp(name + len - 3, ".so") == 0;
}

static int compare_operations(const void *a, const void *b)
{
    const Operation *oa = a;
    const Operation *ob = b;

    if (oa->arity != ob->arity) {
        return ob->arity - oa->arity;
    }
    return strcmp(oa->name, ob->name);
}

static int load_all(const char *dir_path, Operation **ops, size_t *count)
{
    DIR *dir = opendir(dir_path);
    struct dirent *entry;
    char path[1024];
    Operation op;
    Operation *grown;

    *ops = NULL;
    *count = 0;
    if (dir == NULL) {
        return -1;
    }
    while ((entry = readdir(dir)) != NULL) {
        if (!has_so_suffix(entry->d_name)) {
            continue;
        }
        snprintf(path, sizeof(path), "%s/%s", dir_path, entry->d_name);
        if (load_operation(path, &op) != 0) {
            printf("Пропущен файл: %s\n", entry->d_name);
            continue;
        }
        grown = realloc(*ops, sizeof(Operation) * (*count + 1));
        if (grown == NULL) {
            dlclose(op.handle);
            break;
        }
        *ops = grown;
        (*ops)[*count] = op;
        (*count)++;
    }
    closedir(dir);
    if (*count > 1) {
        qsort(*ops, *count, sizeof(Operation), compare_operations);
    }
    return 0;
}

static void unload_all(Operation *ops, size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        dlclose(ops[i].handle);
    }
    free(ops);
}

static void show_menu(const Operation *ops, size_t count)
{
    size_t i;

    printf("Выберите операцию:\n");
    for (i = 0; i < count; i++) {
        printf("%zu. %s\n", i + 1, ops[i].name);
    }
    printf("0. Выход\n");
    printf("Ваш выбор: ");
}

static void run_operation(const Operation *op)
{
    double a;
    double b;
    double result;
    int status;

    if (op->arity == 2) {
        if (!read_two_numbers(&a, &b)) {
            printf("Ошибка: введите два числа через пробел\n");
            return;
        }
        status = ((binary_fn)op->func)(a, b, &result);
    } else {
        if (!read_one_number(&a)) {
            printf("Ошибка: введите одно число\n");
            return;
        }
        status = ((unary_fn)op->func)(a, &result);
    }
    if (status != 0) {
        printf("Ошибка: недопустимая операция (деление на ноль или корень из отрицательного числа)\n");
    } else {
        printf("Результат: %.10g\n", result);
    }
}

int main(int argc, char *argv[])
{
    const char *dir_path = argc > 1 ? argv[1] : DEFAULT_DIR;
    Operation *ops;
    size_t count;
    int choice = -1;

    if (load_all(dir_path, &ops, &count) != 0) {
        printf("Не удалось открыть каталог: %s\n", dir_path);
        return 1;
    }
    if (count == 0) {
        printf("В каталоге %s нет подходящих библиотек\n", dir_path);
        return 1;
    }
    while (choice != 0) {
        show_menu(ops, count);
        if (!read_choice(&choice)) {
            if (feof(stdin)) {
                break;
            }
            printf("Ошибка: неверный выбор\n\n");
            choice = -1;
            continue;
        }
        if (choice == 0) {
            break;
        }
        if (choice < 0 || (size_t)choice > count) {
            printf("Ошибка: неверный выбор\n");
        } else {
            run_operation(&ops[choice - 1]);
        }
        printf("\n");
    }
    unload_all(ops, count);
    return 0;
}
