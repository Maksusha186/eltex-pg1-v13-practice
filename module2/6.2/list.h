#ifndef LIST_H
#define LIST_H

#include <stddef.h>

typedef struct list_node {
    void* data;
    struct list_node* prev;
    struct list_node* next;
} list_node;

typedef int (*list_cmp_fn)(const void* a, const void* b);
typedef void (*list_free_fn)(void* data);

typedef struct {
    list_node* head;
    list_node* tail;
    size_t count;
    list_cmp_fn cmp;
} list;

void list_init(list* l, list_cmp_fn cmp);
list_node* list_insert(list* l, void* data);
void list_reposition(list* l, list_node* node);
void list_remove(list* l, list_node* node);
void list_clear(list* l, list_free_fn free_fn);

#endif
