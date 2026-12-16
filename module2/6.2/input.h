#ifndef INPUT_H
#define INPUT_H

#include <stddef.h>

#define FIELD_LEN 50
#define INPUT_MAX 64

int read_line(const char *prompt, char *buf, size_t size);
int read_int(const char *prompt);
int input_required(const char *label, char *dst, size_t size, int editing);
void input_optional(const char *label, char *dst, size_t size, int editing);

#endif
