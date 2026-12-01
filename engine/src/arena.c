#include <stdlib.h>
#include <string.h>

#include "engine.h"

typedef struct block {
    struct block *next;
    size_t size;
    size_t used;
} block;

static block *head;

void *arena_alloc(size_t n)
{
    size_t header = (sizeof(block) + 15) & ~(size_t)15;
    n = (n + 15) & ~(size_t)15;
    if (!head || head->used + n > head->size) {
        size_t size = n > 65536 ? n : 65536;
        block *b = malloc(header + size);
        if (!b) return NULL;
        b->next = head;
        b->size = size;
        b->used = 0;
        head = b;
    }
    void *p = (char *)head + header + head->used;
    head->used += n;
    memset(p, 0, n);
    return p;
}

void arena_reset(void)
{
    while (head) {
        block *next = head->next;
        free(head);
        head = next;
    }
}
