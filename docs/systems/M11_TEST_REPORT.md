# M11 Test Report

All suites below were executed after the final M11 code changes (`type.h`, `type.c`, `type_check.c`, `layout.c`, `mir_builder.c`, `backend.c`, `cranelift_bridge.h`, `lib.rs`, `tests/vss_native_rt.c`).

## 1. M11 Concurrency & ASan Tests

- **`c_sys_m11.exe`** (`tests/c_systems_m11_concurrency_tests.c`, `/O2`): **PASSED**
  - `[PASS] M11 Send/Sync Type Rules: primitives, Text, Shared (!Send/!Sync), SyncShared, Mutex, Channel, JoinHandle`
  - `[PASS] M11 Concurrency Rejections: E0601 (Shared, edit ref, SyncShared), E0301 (double join, moved Text)`
  - `[PASS] M11 Native Concurrency Module emitted to m11_suite.obj`
- **`c_sys_m11_asan.exe`** (`tests/c_systems_m11_concurrency_tests.c`, `/O1 /fsanitize=address`): **PASSED** (0 ASan errors)
- **`m11_native_verifier_asan.exe`** (`tests/m11_native_verifier.c` + `m11_suite.obj`, `/O1 /fsanitize=address`): **PASSED** (0 ASan errors)
  - Basic `thread_spawn`/`thread_join` scalar (`42`), concurrent `Text` transfer (`alloc=1, drop=1`), 4-thread `SyncShared[Mutex[i64]]` (`4000`), bounded `Channel[Text]` FIFO (`alloc=3, drop=3`), unjoined `JoinHandle` drop, 30x spawn/join stress (`alloc=30, drop=30`), 4-thread TLS error isolation (`alloc=300, drop=300`), repeated join null check, closed-channel send/recv rejection, and unconsumed queued `Text` drop (`alloc=1, drop=1`).
- **ThreadSanitizer (TSan)**: Unavailable on the Windows MSVC host; verified dynamically via MSVC ASan + atomic alloc/drop counters + multi-thread stress tests.

## 2. M11 Concurrency Baseline Benchmark (`tests/m11_bench.ps1`, `opt_level=none`)

- `spawn_join(200)`: `18.47 ms` (`0.092 ms/thread`, `res=19900`)
- `mutex_4t(20k ops)`: `0.40 ms` (`res=20000`)
- `channel_5k(5k msgs)`: `0.41 ms` (`res=12497500`)
- `arc_clone_drop(50k)`: `0.32 ms` (`res=2100000`)
- `seq_4x(8M iters)`: `25.10 ms` (`res=7320`)
- `par_4t(8M iters)`: `7.12 ms` (`res=7320`)

## 3. M3–M10.1 Systems & Standard Runtime Regressions

- **M3–M10.1 Systems + ASan**: M3 (`12/12`), M4, M5, M6, M7/M7.1, M8, CLI `check-systems`, M9, M9.1 (+ ASan), M10 (+ ASan), M10.1 (+ ASan), and Rust `cargo test` (`1 passed; 0 failed`) — **ALL PASSED**.
- **Standard Runtime (`.\vss\vss.exe test`)**: `40 passed, 1 failed (total 41)` — preserved baseline failure `auth_security_test.vss` (exit 1), 0 new regressions.
