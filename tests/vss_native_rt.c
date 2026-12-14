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

static uint8_t g_rt_has_err = 0;
static char g_rt_err_msg[256] = {0};
static int64_t g_inject_fail_after = -1;
static uint64_t g_alloc_count = 0;
static uint64_t g_drop_count = 0;

static void rt_set_error(const char *msg) {
    g_rt_has_err = 1;
    if (msg) {
        snprintf(g_rt_err_msg, sizeof(g_rt_err_msg), "%s", msg);
    } else {
        snprintf(g_rt_err_msg, sizeof(g_rt_err_msg), "unknown runtime error");
    }
}

uint8_t __vss_rt_has_error(void) { return g_rt_has_err; }
const char *__vss_rt_last_error(void) { return g_rt_has_err ? g_rt_err_msg : ""; }
void __vss_rt_clear_error(void) { g_rt_has_err = 0; g_rt_err_msg[0] = '\0'; }
void __vss_rt_inject_alloc_fail_after(int64_t count) { g_inject_fail_after = count; }
void __vss_rt_reset_stats(void) { g_alloc_count = 0; g_drop_count = 0; }
uint64_t __vss_rt_alloc_count(void) { return g_alloc_count; }
uint64_t __vss_rt_drop_count(void) { return g_drop_count; }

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

uint8_t __vss_text_from_literal(const char *lit, uint64_t len, VssNativeText *out) {
    if (!out) {
        rt_set_error("null output text pointer");
        return 0;
    }
    out->ptr = NULL;
    out->len = 0;
    out->cap = 0;
    if (len >= UINT64_MAX - 1 || len > (uint64_t)SIZE_MAX - 1) {
        rt_set_error("text allocation overflow");
        return 0;
    }
    if (g_inject_fail_after == 0) {
        rt_set_error("injected allocation failure");
        return 0;
    }
    if (g_inject_fail_after > 0) {
        g_inject_fail_after--;
    }
    size_t alloc_sz = (size_t)len + 1;
    uint8_t *buf = (uint8_t *)malloc(alloc_sz);
    if (!buf) {
        rt_set_error("out of memory allocating text");
        return 0;
    }
    g_alloc_count++;
    if (lit && len > 0) {
        memcpy(buf, lit, (size_t)len);
    }
    buf[len] = '\0';
    out->ptr = buf;
    out->len = len;
    out->cap = (uint64_t)alloc_sz;
    return 1;
}

void __vss_text_drop(VssNativeText *t) {
    if (!t) return;
    if (t->cap > 0 && t->ptr) {
        free(t->ptr);
        g_drop_count++;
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
    __vss_rt_clear_error();
    __main__();
    if (__vss_rt_has_error()) {
        fprintf(stderr, "runtime error: %s.\n", __vss_rt_last_error());
        return 1;
    }
    return 0;
}
