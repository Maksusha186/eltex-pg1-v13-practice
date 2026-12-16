#include <stdlib.h>
#include "list.h"

static void link_node(list* l, list_node* node)
{
    list_node* cur = l->head;
    while (cur != NULL && l->cmp(cur->data, node->data) <= 0)
    {
        cur = cur->next;
    }
    if (cur == NULL)
    {
        node->prev = l->tail;
        node->next = NULL;
        if (l->tail != NULL)
        {
            l->tail->next = node;
        }
        else
        {
            l->head = node;
        }
        l->tail = node;
    }
    else
    {
        node->next = cur;
        node->prev = cur->prev;
        if (cur->prev != NULL)
        {
            cur->prev->next = node;
        }
        else
        {
            l->head = node;
        }
        cur->prev = node;
    }
    l->count++;
}

static void unlink_node(list* l, list_node* node)
{
    if (node->prev != NULL)
    {
        node->prev->next = node->next;
    }
    else
    {
        l->head = node->next;
    }
    if (node->next != NULL)
    {
        node->next->prev = node->prev;
    }
    else
    {
        l->tail = node->prev;
    }
    node->prev = NULL;
    node->next = NULL;
    l->count--;
}

void list_init(list* l, list_cmp_fn cmp)
{
    l->head = NULL;
    l->tail = NULL;
    l->count = 0;
    l->cmp = cmp;
}

list_node* list_insert(list* l, void* data)
{
    list_node* node = malloc(sizeof(list_node));
    if (node == NULL)
    {
        return NULL;
    }
    node->data = data;
    link_node(l, node);
    return node;
}

void list_reposition(list* l, list_node* node)
{
    unlink_node(l, node);
    link_node(l, node);
}

void list_remove(list* l, list_node* node)
{
    unlink_node(l, node);
    free(node);
}

void list_clear(list* l, list_free_fn free_fn)
{
    list_node* cur = l->head;
    while (cur != NULL)
    {
        list_node* next = cur->next;
        if (free_fn != NULL)
        {
            free_fn(cur->data);
        }
        free(cur);
        cur = next;
    }
    l->head = NULL;
    l->tail = NULL;
    l->count = 0;
}
