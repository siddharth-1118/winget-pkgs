# M11 Concurrency Memory Model

## Core Guarantees

1. **Ownership Transfer on Thread Spawn (`thread_spawn`)**:
   - Passing a non-`Copy` `Send` value (such as `Text`, `SyncShared[T]`, `Mutex[T]`, `Channel[T]`) into `thread_spawn(task_fn, arg)` transfers ownership into the child thread.
   - The caller's slot is zeroed only after OS thread creation succeeds (`_beginthreadex != 0`).
   - Borrowed references (`view T`, `edit T`) to parent stack frames are rejected at `thread_spawn` (`E0601`) because they are not `'static`.
2. **Thread Join & Destruction (`thread_join`)**:
   - `JoinHandle[R]` is non-`Copy` and `Send` (`!Sync`), enforcing single consumption (`E0301` on double `thread_join`).
   - Dropping an unjoined `JoinHandle[R]` (`__vss_join_handle_drop`) blocks on `WaitForSingleObject` before freeing `arg_buf`/`ret_buf`/`VssJoinHandle`, preventing use-after-free.
3. **Happens-Before Relationships**:
   - **Spawn**: Parent writes `arg_buf` before `_beginthreadex`, which establishes a happens-before edge to the child's `vss_thread_entry`.
   - **Join**: Child writes `ret_buf` and `child_has_err` before thread exit; `WaitForSingleObject(INFINITE)` establishes a happens-before edge to the parent reading `ret_buf` / propagating error.
   - **Mutex & Channel**: Protected by Windows `CRITICAL_SECTION` (`EnterCriticalSection` / `LeaveCriticalSection`) and `CONDITION_VARIABLE`.
   - **SyncShared**: Atomic reference counting via `InterlockedIncrement64` / `InterlockedDecrement64` (full barrier on x86_64) before freeing inner state on count `0`.
4. **Thread-Isolated Runtime Error State**:
   - `g_rt_has_err`, `g_rt_err_msg`, and `g_inject_fail_after` are thread-local (`__declspec(thread)` / `_Thread_local`).
   - Child errors are captured into `VssJoinHandle` and propagated to the parent's TLS error state on `thread_join`.
