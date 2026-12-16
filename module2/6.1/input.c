#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "input.h"

int read_line(const char *prompt, char *buf, size_t size)
{
    char tmp[512];
    size_t len;
    int has_newline = 0;

    printf("%s", prompt);
    if (fgets(tmp, sizeof(tmp), stdin) == NULL) {
        buf[0] = '\0';
        return 0;
    }
    len = strlen(tmp);
    while (len > 0 && (tmp[len - 1] == '\n' || tmp[len - 1] == '\r')) {
        tmp[--len] = '\0';
        has_newline = 1;
    }
    if (!has_newline) {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {
        }
    }
    if (len >= size) {
        len = size - 1;
        while (len > 0 && ((unsigned char)tmp[len] & 0xC0) == 0x80) {
            len--;
        }
        tmp[len] = '\0';
    }
    memcpy(buf, tmp, len + 1);
    return 1;
}

int read_int(const char *prompt)
{
    char buf[32];
    char *end;
    long value;

    if (!read_line(prompt, buf, sizeof(buf))) {
        return 0;
    }
    value = strtol(buf, &end, 10);
    if (end == buf || *end != '\0' || value < 0 || value > 1000000) {
        return -1;
    }
    return (int)value;
}

int input_required(const char *label, char *dst, size_t size, int editing)
{
    char buf[INPUT_MAX];

    for (;;) {
        if (editing) {
            printf("%s [%s]: ", label, dst);
        } else {
            printf("%s: ", label);
        }
        if (!read_line("", buf, size)) {
            return 0;
        }
        if (buf[0] != '\0') {
            strcpy(dst, buf);
            return 1;
        }
        if (editing && dst[0] != '\0') {
            return 1;
        }
        printf("Поле обязательно\n");
    }
}

void input_optional(const char *label, char *dst, size_t size, int editing)
{
    char buf[INPUT_MAX];

    if (editing) {
        printf("%s [%s] (- очистить): ", label, dst);
    } else {
        printf("%s: ", label);
    }
    if (!read_line("", buf, size)) {
        return;
    }
    if (buf[0] == '\0') {
        return;
    }
    if (strcmp(buf, "-") == 0) {
        dst[0] = '\0';
        return;
    }
    strcpy(dst, buf);
}
