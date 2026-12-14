# M11 Shared Ownership & Synchronization

## Primitives Implemented (`tests/vss_native_rt.c`, `vss/src/systems/backend.c`)

1. **`Shared[T]`** (`!Send`, `!Sync`, non-`Copy`):
   - `VssSharedBox { uint64_t rc; uint64_t size; void (*drop_fn)(void *); uint8_t data[]; }`
   - Non-atomic refcount; rejected across `thread_spawn` and inside `SyncShared[T]` (`E0601`).
2. **`SyncShared[T]`** (`Send + Sync` iff `T: Send + Sync`, non-`Copy`):
   - `VssSyncSharedBox { volatile LONG64 rc; uint64_t size; void (*drop_fn)(void *); uint8_t data[]; }`
   - `sync_shared_new(val)`: initializes `rc = 1` (transfers ownership of non-`Copy` `val`).
   - `sync_shared_clone(view s)`: atomically increments `rc` (`InterlockedIncrement64`).
   - `sync_shared_inner(view s) -> view T`: returns immutable `view` borrow to inner `data` tied to `s`'s borrow lifetime.
   - `sync_shared_get(view s) -> T`: reads `Copy` scalar value.
   - `__vss_sync_shared_drop`: atomically decrements `rc` (`InterlockedDecrement64`); when `0`, runs `drop_fn(b->data)` and frees box.
3. **`Mutex[T]`** (`Send + Sync` iff `T: Send`, non-`Copy`):
   - `VssMutexBox { CRITICAL_SECTION cs; uint64_t size; void (*drop_fn)(void *); uint8_t data[]; }`
   - Operations: `mutex_new`, `mutex_get`, `mutex_set`, `mutex_add`, `__vss_mutex_drop`.
   - Verified with 4 concurrent threads incrementing a shared `SyncShared[Mutex[i64]]` (`4 * 100 * 10 = 4000`) under ASan.
