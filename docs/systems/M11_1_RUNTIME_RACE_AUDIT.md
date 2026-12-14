# M11.1 Runtime Race & TSan Audit

## Race Detection Execution
- **Tool**: GCC 11.4.0 ThreadSanitizer (`gcc -std=c11 -O1 -g -fsanitize=thread -pthread`) on Linux ELF64 (`x86_64-unknown-linux-gnu`) in WSL `Ubuntu-22.04` (run with `setarch x86_64 -R` to accommodate WSL2 ASLR shadow-mapping layout).
- **Target**: Generated Cranelift Linux ELF64 object `m11_1_suite_linux.o` linked with `tests/m11_1_native_verifier.c` (`vss/runtime/vss_native_rt.c` POSIX `pthread` backend).
- **Cases Covered Under TSan**:
  1. `m11_1_sync_shared_contention`: 4 concurrent threads cloning and dropping `SyncShared[Text]` 50 times each (`alloc=1, drop=1`).
  2. `m11_1_mpmc_channel`: 2 concurrent producers and 2 concurrent consumers over bounded `Channel[Text]` (`cap=2`, `alloc=10, drop=10`).
  3. `m11_1_mutex_contention`: 4 concurrent threads mutating `SyncShared[Mutex[i64]]` (`800`).
  4. `m11_1_closed_channel_text`, `m11_1_sync_shared_oom_text`, `m11_1_thread_spawn_oom_text`, and `__vss_sync_shared_clone(NULL)` guard.
- **Result**: **0 ThreadSanitizer race reports, 0 leaks, exit code 0.**
- **Windows Host**: Verified under MSVC AddressSanitizer (`/fsanitize=address`) with 0 errors.
