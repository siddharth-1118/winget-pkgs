# M11.1 Memory Ordering Audit

Every synchronization primitive in `vss/runtime/vss_native_rt.c` was audited across both Windows x64 and POSIX `pthread`:

| Primitive | Data Protected | Publish Operation | Observe Operation | Ordering & Sufficiency |
| --- | --- | --- | --- | --- |
| `SyncShared[T]` refcount | `VssSyncSharedBox.data` | `InterlockedCompareExchange64` (Win) / `__atomic_compare_exchange_n(..., __ATOMIC_RELAXED)` (POSIX) on clone; `InterlockedDecrement64` / `__atomic_sub_fetch(..., __ATOMIC_ACQ_REL)` on drop | `InterlockedDecrement64 == 0` / `__ATOMIC_ACQ_REL == 0` before `drop_fn(b->data)` & `free(b)` | Release on every non-final drop synchronizes-with Acquire on the final `rc == 0` drop, guaranteeing all reads complete before destruction. |
| `Mutex[T]` | `VssMutexBox.data` | `LeaveCriticalSection` / `pthread_mutex_unlock` | `EnterCriticalSection` / `pthread_mutex_lock` | Full acquire/release mutex semantics. |
| `Channel[T]` | `VssChannelBox` ring buffer & `closed` flag | `LeaveCriticalSection` / `pthread_mutex_unlock` + `WakeConditionVariable` / `pthread_cond_signal` | `EnterCriticalSection` / `pthread_mutex_lock` + `SleepConditionVariableCS` / `pthread_cond_wait` | FIFO slots and `closed` state are strictly mutex-protected. |
| `Thread` spawn/join | `arg_buf`, `ret_buf`, `child_has_err` | Parent writes `arg_buf` before `_beginthreadex`/`pthread_create`; child writes `ret_buf` before thread exit | Child reads `arg_buf` in `vss_thread_entry`; parent reads `ret_buf` after `WaitForSingleObject`/`pthread_join` | OS thread creation and join establish formal happens-before edges. |
| Stats (`g_alloc_count`, `g_drop_count`) | Diagnostic counters | `InterlockedIncrement64` / `__atomic_fetch_add(..., __ATOMIC_RELAXED)` | `InterlockedCompareExchange64` / `__atomic_load_n(..., __ATOMIC_SEQ_CST)` | Race-free atomic counters (verified under TSan). |
