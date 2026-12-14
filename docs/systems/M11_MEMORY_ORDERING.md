# M11 Memory Ordering Guarantees

1. **Thread Spawn / Join**:
   - `_beginthreadex` synchronizes-with the start of `vss_thread_entry`; `arg_buf` writes by the parent are visible to the child.
   - Child thread completion synchronizes-with `WaitForSingleObject(INFINITE)` returning in `__vss_thread_join`; `ret_buf` and `child_has_err` writes are visible to the joining thread.
2. **Atomic Reference Counting (`SyncShared[T]`)**:
   - `InterlockedIncrement64` and `InterlockedDecrement64` provide full sequential-consistency hardware barriers on x86_64 (`lock xadd`), ensuring all reads/writes through `SyncShared[T]` happen-before the final `rc == 0` destruction.
3. **Mutex & Channel (`CRITICAL_SECTION` / `CONDITION_VARIABLE`)**:
   - `EnterCriticalSection` (acquire) and `LeaveCriticalSection` (release) establish a total happens-before order over protected `VssMutexBox` data and `VssChannelBox` ring-buffer slots.
4. **Thread-Local Error State**:
   - `__declspec(thread)` storage has no cross-thread sharing; zero synchronization needed except explicit handoff via `VssJoinHandle` at spawn/join boundaries.
