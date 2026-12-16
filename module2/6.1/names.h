#ifndef NAMES_H
#define NAMES_H
#include "string.h"
#define FIRST_NAME_LENGTH 50
#define MIDDLE_NAME_LENGTH 50
#define LAST_NAME_LENGTH 50
typedef struct {
    char last_name[LAST_NAME_LENGTH + 1];
    char first_name[FIRST_NAME_LENGTH + 1];
    char middle_name[MIDDLE_NAME_LENGTH + 1];
} names;
void init_names(names* n);
#endif