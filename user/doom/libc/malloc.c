// Simple bump allocator with free list
// Sufficient for doom's memory needs

#include <stddef.h>
#include <stdint.h>

static char heap_storage[16 * 1024 * 1024]; // 16MB heap in BSS
static char *heap_ptr = 0;

typedef struct Block {
    size_t size;
    struct Block *next;
    int free;
} Block;

#define BLOCK_SIZE sizeof(Block)
#define ALIGN(x) (((x) + 7) & ~7)

static Block *free_list = NULL;

static Block *find_free(size_t size)
{
    Block *b = free_list;
    while (b) {
        if (b->free && b->size >= size) return b;
        b = b->next;
    }
    return NULL;
}

void *malloc(size_t size)
{
    if (size == 0) return NULL;
    size = ALIGN(size);

    // Try free list first
    Block *b = find_free(size);
    if (b) {
        b->free = 0;
        return (void *)(b + 1);
    }

    // Bump allocate
    if (heap_ptr == 0) heap_ptr = heap_storage;

    b = (Block *)heap_ptr;
    heap_ptr += BLOCK_SIZE + size;

    b->size = size;
    b->next = free_list;
    b->free = 0;
    free_list = b;

    return (void *)(b + 1);
}

void free(void *ptr)
{
    if (!ptr) return;
    Block *b = (Block *)ptr - 1;
    b->free = 1;
}

void *calloc(size_t nmemb, size_t size)
{
    size_t total = nmemb * size;
    void *p = malloc(total);
    if (p) {
        unsigned char *c = p;
        for (size_t i = 0; i < total; i++) c[i] = 0;
    }
    return p;
}

void *realloc(void *ptr, size_t size)
{
    if (!ptr) return malloc(size);
    if (size == 0) { free(ptr); return NULL; }

    Block *b = (Block *)ptr - 1;
    if (b->size >= size) return ptr;

    void *new = malloc(size);
    if (new) {
        unsigned char *d = new, *s = ptr;
        for (size_t i = 0; i < b->size; i++) d[i] = s[i];
        free(ptr);
    }
    return new;
}

char *strdup(const char *s)
{
    size_t len = 0;
    const char *p = s;
    while (*p++) len++;
    char *d = malloc(len + 1);
    if (d) {
        for (size_t i = 0; i <= len; i++) d[i] = s[i];
    }
    return d;
}
