# M11 Limitations

1. **Race Detector Availability**:
   - ThreadSanitizer (TSan) is not available in the Windows MSVC toolchain on this host; dynamic verification used MSVC AddressSanitizer (`/fsanitize=address`), atomic allocation/drop counters, and multi-thread stress tests. Passing ASan + stress tests does not mathematically prove the absence of all data races across untested schedules.
2. **Platform Scope**:
   - Native thread, mutex, and channel runtime primitives are implemented and verified for **Windows x64** (`_WIN32`); POSIX `pthread` fallback is not compiled/tested on Linux/macOS targets in M11.
3. **Language / API Scope**:
   - `Shared[T]`, `SyncShared[T]`, and `Mutex[T]` support `Copy` scalars, `Text`, and nested concurrency handles as inner `drop_fn` payloads; arbitrary user `Shape`/`Tuple`/`Array` inner drops inside `Shared`/`Mutex` are rejected (`E0701`).
   - `RwLock[T]`, `Weak[T]`, `SyncWeak[T]`, detached threads, and `async`/`await` state machines are not implemented in M11.
   - Deadlocks (e.g., lock-ordering cycles or unclosed channels with blocked receivers) are not statically prevented by the type system.
