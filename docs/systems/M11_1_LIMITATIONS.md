# M11.1 Limitations

1. **Test Hooks in Production Runtime**:
   - `vss/runtime/vss_native_rt.c` currently includes `__vss_rt_inject_alloc_fail_after` and atomic `g_alloc_count`/`g_drop_count` counters inline (can be gated behind `#ifdef VSS_RT_TEST_HOOKS` in a future cleanup if desired).
2. **Unsupported Concurrency Features (Unchanged from M11)**:
   - `RwLock[T]`, `Weak[T]`, `SyncWeak[T]`, detached threads, and `async`/`await` state machines are not implemented.
   - `Shared`/`SyncShared`/`Mutex` inner drops support `Copy` scalars, `Text`, and nested concurrency handles (`E0701` otherwise).
   - Deadlocks (lock cycles or unclosed channels) are not statically prevented.
3. **macOS Hardware Execution**:
   - Linux ELF64 TSan and Windows x64 ASan execution are verified; macOS runtime execution was not tested on Apple hardware.
