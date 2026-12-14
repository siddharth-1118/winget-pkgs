#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void __main__(void);

typedef struct {
    uint8_t *ptr;
    uint64_t len;
    uint64_t cap;
} VssNativeText;

void __vss_say_i64(int64_t v) {
    printf("%lld\n", (long long)v);
}

void __vss_say_u64(uint64_t v) {
    printf("%llu\n", (unsigned long long)v);
}

void __vss_say_f64(double v) {
    printf("%g\n", v);
}

void __vss_say_bool(uint8_t v) {
    printf("%s\n", v ? "yes" : "no");
}

void __vss_text_from_literal(const char *lit, uint64_t len, VssNativeText *out) {
    if (!out) return;
    if (len >= UINT64_MAX - 1) {
        fprintf(stderr, "runtime error: text allocation overflow.\n");
        exit(1);
    }
    size_t alloc_sz = (size_t)len + 1;
    uint8_t *buf = (uint8_t *)malloc(alloc_sz);
    if (!buf) {
        fprintf(stderr, "runtime error: out of memory allocating text.\n");
        exit(1);
    }
    if (lit && len > 0) {
        memcpy(buf, lit, (size_t)len);
    }
    buf[len] = '\0';
    out->ptr = buf;
    out->len = len;
    out->cap = (uint64_t)alloc_sz;
}

void __vss_text_drop(VssNativeText *t) {
    if (!t) return;
    if (t->cap > 0 && t->ptr) {
        free(t->ptr);
    }
    t->ptr = NULL;
    t->len = 0;
    t->cap = 0;
}

int64_t __vss_text_len(const VssNativeText *t) {
    if (!t) return 0;
    return (int64_t)t->len;
}

void __vss_say_text(const VssNativeText *t) {
    if (t && t->ptr && t->len > 0) {
        fwrite(t->ptr, 1, (size_t)t->len, stdout);
    }
    putchar('\n');
}

void __vss_bounds_trap(void) {
    fprintf(stderr, "runtime error: array index out of bounds.\n");
    exit(1);
}

int main(void) {
    __main__();
    return 0;
}
