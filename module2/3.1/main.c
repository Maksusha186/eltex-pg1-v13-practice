#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/stat.h>

#define PERM_MASK 07777

static int read_line(char *buf, size_t size)
{
    size_t len;

    if (fgets(buf, (int)size, stdin) == NULL) {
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

static int parse_numeric_mode(const char *s, mode_t *mode)
{
    size_t len = strlen(s);
    size_t i;
    long v;

    if (len < 1 || len > 4) {
        return -1;
    }
    for (i = 0; i < len; i++) {
        if (s[i] < '0' || s[i] > '7') {
            return -1;
        }
    }
    v = strtol(s, NULL, 8);
    *mode = (mode_t)v;
    return 0;
}

static int letters_to_mode(const char *s, mode_t *mode)
{
    static const mode_t bits[9] = {
        S_IRUSR, S_IWUSR, S_IXUSR,
        S_IRGRP, S_IWGRP, S_IXGRP,
        S_IROTH, S_IWOTH, S_IXOTH
    };
    static const char want[] = "rwxrwxrwx";
    size_t len = strlen(s);
    mode_t result = 0;
    int i;
    char c;

    if (len == 10) {
        s++;
    } else if (len != 9) {
        return -1;
    }
    for (i = 0; i < 9; i++) {
        c = s[i];
        if (c == want[i]) {
            result |= bits[i];
            continue;
        }
        if (c == '-') {
            continue;
        }
        if (i == 2 && (c == 's' || c == 'S')) {
            result |= S_ISUID;
            if (c == 's') {
                result |= S_IXUSR;
            }
            continue;
        }
        if (i == 5 && (c == 's' || c == 'S')) {
            result |= S_ISGID;
            if (c == 's') {
                result |= S_IXGRP;
            }
            continue;
        }
        if (i == 8 && (c == 't' || c == 'T')) {
            result |= S_ISVTX;
            if (c == 't') {
                result |= S_IXOTH;
            }
            continue;
        }
        return -1;
    }
    *mode = result;
    return 0;
}

static int parse_mode(const char *s, mode_t *mode)
{
    if (isdigit((unsigned char)s[0])) {
        return parse_numeric_mode(s, mode);
    }
    return letters_to_mode(s, mode);
}

static int apply_clause(const char *clause, mode_t *mode)
{
    const char *p = clause;
    int u = 0;
    int g = 0;
    int o = 0;
    char op;
    mode_t bits = 0;
    mode_t clear = 0;
    mode_t numeric;

    if (parse_numeric_mode(clause, &numeric) == 0) {
        *mode = numeric;
        return 0;
    }
    while (*p == 'u' || *p == 'g' || *p == 'o' || *p == 'a') {
        if (*p == 'u' || *p == 'a') {
            u = 1;
        }
        if (*p == 'g' || *p == 'a') {
            g = 1;
        }
        if (*p == 'o' || *p == 'a') {
            o = 1;
        }
        p++;
    }
    if (!u && !g && !o) {
        u = g = o = 1;
    }
    if (*p != '+' && *p != '-' && *p != '=') {
        return -1;
    }
    op = *p++;
    while (*p != '\0') {
        switch (*p) {
        case 'r':
            if (u) bits |= S_IRUSR;
            if (g) bits |= S_IRGRP;
            if (o) bits |= S_IROTH;
            break;
        case 'w':
            if (u) bits |= S_IWUSR;
            if (g) bits |= S_IWGRP;
            if (o) bits |= S_IWOTH;
            break;
        case 'x':
            if (u) bits |= S_IXUSR;
            if (g) bits |= S_IXGRP;
            if (o) bits |= S_IXOTH;
            break;
        case 's':
            if (u) bits |= S_ISUID;
            if (g) bits |= S_ISGID;
            break;
        case 't':
            if (o) bits |= S_ISVTX;
            break;
        default:
            return -1;
        }
        p++;
    }
    if (u) clear |= S_IRWXU | S_ISUID;
    if (g) clear |= S_IRWXG | S_ISGID;
    if (o) clear |= S_IRWXO | S_ISVTX;
    if (op == '+') {
        *mode |= bits;
    } else if (op == '-') {
        *mode &= ~bits;
    } else {
        *mode &= ~clear;
        *mode |= bits;
    }
    return 0;
}

static int modify_mode(mode_t current, const char *cmd, mode_t *out)
{
    char buf[128];
    char *token;
    mode_t mode = current;
    int count = 0;

    if (strlen(cmd) >= sizeof(buf)) {
        return -1;
    }
    strcpy(buf, cmd);
    token = strtok(buf, ",");
    while (token != NULL) {
        if (apply_clause(token, &mode) != 0) {
            return -1;
        }
        count++;
        token = strtok(NULL, ",");
    }
    if (count == 0) {
        return -1;
    }
    *out = mode;
    return 0;
}

static void print_bits(mode_t mode)
{
    int i;

    for (i = 11; i >= 0; i--) {
        putchar(((mode >> i) & 1) ? '1' : '0');
        if (i % 3 == 0 && i != 0) {
            putchar(' ');
        }
    }
}

static void print_letters(mode_t mode)
{
    char s[10];

    s[0] = (mode & S_IRUSR) ? 'r' : '-';
    s[1] = (mode & S_IWUSR) ? 'w' : '-';
    if (mode & S_ISUID) {
        s[2] = (mode & S_IXUSR) ? 's' : 'S';
    } else {
        s[2] = (mode & S_IXUSR) ? 'x' : '-';
    }
    s[3] = (mode & S_IRGRP) ? 'r' : '-';
    s[4] = (mode & S_IWGRP) ? 'w' : '-';
    if (mode & S_ISGID) {
        s[5] = (mode & S_IXGRP) ? 's' : 'S';
    } else {
        s[5] = (mode & S_IXGRP) ? 'x' : '-';
    }
    s[6] = (mode & S_IROTH) ? 'r' : '-';
    s[7] = (mode & S_IWOTH) ? 'w' : '-';
    if (mode & S_ISVTX) {
        s[8] = (mode & S_IXOTH) ? 't' : 'T';
    } else {
        s[8] = (mode & S_IXOTH) ? 'x' : '-';
    }
    s[9] = '\0';
    printf("%s", s);
}

static void print_numeric(mode_t mode)
{
    printf("%04o", (unsigned int)(mode & PERM_MASK));
}

static char type_char(mode_t mode)
{
    if (S_ISDIR(mode)) return 'd';
    if (S_ISLNK(mode)) return 'l';
    if (S_ISCHR(mode)) return 'c';
    if (S_ISBLK(mode)) return 'b';
    if (S_ISFIFO(mode)) return 'p';
    if (S_ISSOCK(mode)) return 's';
    return '-';
}

static void print_all(mode_t mode, char type)
{
    mode &= PERM_MASK;
    printf("Буквенное: ");
    if (type != '\0') {
        putchar(type);
    }
    print_letters(mode);
    printf("\nЦифровое: ");
    print_numeric(mode);
    printf("\nБитовое: ");
    print_bits(mode);
    printf("\n");
}

static void menu_parse(void)
{
    char buf[128];
    mode_t mode;

    printf("Введите права (например rwxr-xr-x или 755): ");
    if (!read_line(buf, sizeof(buf))) {
        return;
    }
    if (parse_mode(buf, &mode) != 0) {
        printf("Ошибка: неверный формат прав\n");
        return;
    }
    print_all(mode, '\0');
}

static void menu_file(void)
{
    char buf[512];
    struct stat st;

    printf("Введите имя файла: ");
    if (!read_line(buf, sizeof(buf))) {
        return;
    }
    if (lstat(buf, &st) != 0) {
        perror("Ошибка");
        return;
    }
    print_all(st.st_mode, type_char(st.st_mode));
    printf("Сравните с выводом: ls -l %s\n", buf);
}

static void menu_chmod(void)
{
    char buf[128];
    mode_t mode;
    mode_t updated;

    printf("Введите начальные права (например 644 или rw-r--r--): ");
    if (!read_line(buf, sizeof(buf))) {
        return;
    }
    if (parse_mode(buf, &mode) != 0) {
        printf("Ошибка: неверный формат прав\n");
        return;
    }
    mode &= PERM_MASK;
    print_all(mode, '\0');
    for (;;) {
        printf("Команда chmod (например u+x,g-w,o=r или 755; пустая строка - назад): ");
        if (!read_line(buf, sizeof(buf)) || buf[0] == '\0') {
            return;
        }
        if (modify_mode(mode, buf, &updated) != 0) {
            printf("Ошибка: неверная команда\n");
            continue;
        }
        mode = updated & PERM_MASK;
        print_all(mode, '\0');
    }
}

static void show_menu(void)
{
    printf("Выберите действие:\n");
    printf("1. Разобрать права (буквы или цифры)\n");
    printf("2. Показать права файла\n");
    printf("3. Изменить права командой chmod\n");
    printf("0. Выход\n");
    printf("Ваш выбор: ");
}

int main(void)
{
    int choice = -1;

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
            menu_parse();
            break;
        case 2:
            menu_file();
            break;
        case 3:
            menu_chmod();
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
