/*
 * buffer.c - Sınırlı tampon işlemleri.
 */
#include "buffer.h"

#include <stdlib.h>

int buffer_init(Buffer *b, int capacity)
{
    b->items = calloc((size_t)capacity, sizeof *b->items);
    b->capacity = capacity;
    b->count = 0;
    b->head = 0;
    return b->items != NULL ? 0 : -1;
}

void buffer_destroy(Buffer *b)
{
    free(b->items);
    b->items = NULL;
}

bool buffer_full(const Buffer *b)
{
    return b->count == b->capacity;
}

bool buffer_empty(const Buffer *b)
{
    return b->count == 0;
}

bool buffer_put(Buffer *b, Item item)
{
    if (buffer_full(b)) {
        return false;
    }
    b->items[(b->head + b->count) % b->capacity] = item;
    b->count++;
    return true;
}

bool buffer_take(Buffer *b, Item *item)
{
    if (buffer_empty(b)) {
        return false;
    }
    *item = b->items[b->head];
    b->head = (b->head + 1) % b->capacity;
    b->count--;
    return true;
}
