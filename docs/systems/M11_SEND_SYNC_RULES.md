# M11 Send and Sync Rules

Implemented in `vss/src/systems/type.c` (`vss_sys_type_is_send`, `vss_sys_type_is_sync`) and enforced in `vss/src/systems/type_check.c` with diagnostic `E0601`.

| Type | `Send` | `Sync` | Rule & Rationale |
| --- | --- | --- | --- |
| Primitives (`i8`–`i64`, `u8`–`u64`, `f32`, `f64`, `bool`, `char`, `unit`, `fn`) | Yes | Yes | Immutable/value-copied representations. |
| `Text` | Yes | Yes | Unique ownership on move; immutable `view Text` has no interior mutability. |
| `[T; N]`, `(T...)`, `Shape`, `Choices`, `Option[T]` | If all fields `Send` | If all fields `Sync` | Structurally derived recursively. |
| `view T` | If `T: Sync` | If `T: Sync` | Immutable shared borrow (`thread_spawn` additionally rejects non-`'static` refs). |
| `edit T` | If `T: Send` | **No** | Mutable reference cannot be shared concurrently (`thread_spawn` rejects non-`'static` refs). |
| `Shared[T]` | **No** | **No** | Non-atomic reference counting (`!Send`, `!Sync`). |
| `SyncShared[T]` | If `T: Send + Sync` | If `T: Send + Sync` | Atomic reference counting (`Interlocked*`), immutable `view` inner access. |
| `Mutex[T]` | If `T: Send` | If `T: Send` | `CRITICAL_SECTION` mutual exclusion provides `Sync`. |
| `Channel[T]` | If `T: Send` | If `T: Send` | Synchronized bounded FIFO transfers ownership of `T`. |
| `JoinHandle[T]` | If `T: Send` | **No** | Single-owner join handle (`!Sync`, non-`Copy`). |
| `Slice[T]`, unknown/error | **No** | **No** | Conservatively rejected. |
