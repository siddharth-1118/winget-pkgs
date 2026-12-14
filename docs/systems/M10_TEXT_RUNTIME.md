# M10 Text Representation and Runtime

## Representation

Systems `Text` uses a 24-byte owned struct (`align = 8` on 64-bit targets):

```c
typedef struct {
    uint8_t *ptr;
    uint64_t len;
    uint64_t cap;
} VssNativeText;
```

## Runtime Functions (`tests/vss_native_rt.c`)

- `__vss_text_from_literal(const char *lit, uint64_t len, VssNativeText *out)`: Allocates `len + 1` bytes on the heap, copies `len` bytes, NUL-terminates, and initializes `ptr`, `len`, `cap = len + 1`. Exits on allocation failure.
- `__vss_text_drop(VssNativeText *t)`: Frees `t->ptr` if `t && t->cap > 0 && t->ptr`, then zeroes `ptr`, `len`, and `cap` (idempotent).
- `__vss_text_len(const VssNativeText *t) -> uint64_t`: Returns `t ? t->len : 0`.
- `__vss_say_text(const VssNativeText *t)`: Writes `t->len` bytes to `stdout` followed by `\n`.

## Ownership Rules

- String literals are emitted into static Cranelift rodata globals (`DATA_ADDR`) and materialized into a `Text` stack slot via `__vss_text_from_literal`.
- Moving a `Text` local (assignment, aggregate construction, function return, or function argument) copies the 24-byte struct to the destination and zeroes the source slot (`MEM_ZERO`) so any subsequent drop on the moved-from slot is a safe no-op.
- Both empty (`""`), ASCII, UTF-8 non-ASCII, and large (4096-byte) `Text` values use the same representation and ownership lifecycle.
