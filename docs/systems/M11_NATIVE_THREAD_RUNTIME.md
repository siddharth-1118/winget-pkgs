# M11 Native Thread Runtime

Implemented in `tests/vss_native_rt.c` for Windows x64 (`_WIN32` using `_beginthreadex`, `WaitForSingleObject`, `CloseHandle`, `__declspec(thread)`).

## Runtime Global Audit

| Global Variable | Classification | Synchronization / Isolation |
| --- | --- | --- |
| `g_rt_has_err` | Thread-local | `__declspec(thread)` / `_Thread_local` |
| `g_rt_err_msg[256]` | Thread-local | `__declspec(thread)` / `_Thread_local` |
| `g_inject_fail_after` | Thread-local | `__declspec(thread)` / `_Thread_local` |
| `g_alloc_count` | Shared atomic | `InterlockedIncrement64` / `InterlockedExchange64` / `InterlockedCompareExchange64` |
| `g_drop_count` | Shared atomic | `InterlockedIncrement64` / `InterlockedExchange64` / `InterlockedCompareExchange64` |

## Thread Lifecycle

- **Spawn (`__vss_thread_spawn`)**: Allocates `VssJoinHandle`, copies `arg_size` bytes into `arg_buf`, allocates zeroed `ret_buf`, and launches `_beginthreadex`. Only if `_beginthreadex` succeeds and `move_arg == 1` is `arg_ptr` zeroed. On failure, frees buffers and sets TLS error `"thread creation failed"`.
- **Entry (`vss_thread_entry`)**: Clears child TLS error, runs Cranelift-generated trampoline `__vss_tramp_<worker>_<id>(arg_buf, ret_buf)`, captures child TLS error into `VssJoinHandle`, and clears child TLS state before exit.
- **Join (`__vss_thread_join`)**: Consumes `*handle_slot = NULL`, waits with `WaitForSingleObject(INFINITE)`, closes `HANDLE`, propagates `child_has_err` into caller's TLS error (zeroing `out_ret` on error), or copies `ret_buf` to `out_ret`.
- **Drop (`__vss_join_handle_drop`)**: If dropped unjoined, waits on `WaitForSingleObject(INFINITE)` before freeing `VssJoinHandle` and buffers.
