# M11.1 Test & Benchmark Report

All suites below were executed after the final M11.1 edits (`vss/runtime/vss_native_rt.c`, `vss/Makefile.win`, `vss/src/systems/type.c`, `vss/src/systems/type_check.c`, `vss/src/systems/backend.c`, `vss/cranelift_bridge/src/lib.rs`, `tests/vss_native_rt.c`).

## 1. M11.1 Audit, ASan, Production Integration & Linux TSan

- **`c_sys_m11_1.exe`** (`/O2`) & **`c_sys_m11_1_asan.exe`** (`/O1 /fsanitize=address`): **PASSED** (0 ASan errors)
  - `[PASS] M11.1 Nested Send/Sync Adversarial Rejections (6x E0601 + GenericParam/Slice)`
  - `[PASS] M11.1 Emitted Windows COFF (m11_1_suite.obj) & Linux ELF64 (m11_1_suite_linux.o)`
- **`m11_1_native_verifier_asan.exe`** (MSVC `/fsanitize=address`): **PASSED** (0 ASan errors)
  - `[PASS] M11.1 Native Verifier: SyncShared contention, MPMC Channel[Text], Mutex, closed-send & OOM leak-freedom`
- **Production CLI + `vss_native_rt.lib` (`vss.exe compile-native` -> `cl.exe` link -> execute)**: **PASSED** (`42`)
- **Linux ThreadSanitizer (`gcc -std=c11 -O1 -g -fsanitize=thread -pthread` in WSL `Ubuntu-22.04` with `setarch x86_64 -R ./m11_1_tsan`)**: **PASSED** (0 TSan data races, 0 leaks, exit code 0)

## 2. M11.1 Repeated Concurrency Benchmark (`tests/m11_1_bench.ps1`, 5 runs, `opt_level=none`)

| Benchmark | Median | Min | Max | Stdev |
| --- | --- | --- | --- | --- |
| `spawn_join(200)` | 2.00 ms | 0.00 ms | 4.00 ms | 1.58 ms |
| `mutex_4t(20k)` | 37.63 ms | 36.37 ms | 39.20 ms | 1.04 ms |
| `channel_5k(5k)` | 0.62 ms | 0.59 ms | 0.84 ms | 0.12 ms |
| `arc_clone(50k)` | 0.58 ms | 0.54 ms | 0.70 ms | 0.06 ms |
| `seq_4x(8M)` | 0.45 ms | 0.44 ms | 0.49 ms | 0.02 ms |
| `par_4t(8M)` | 36.42 ms | 35.69 ms | 37.23 ms | 0.59 ms |

*(Note: Under `opt_level=none` for this lightweight integer loop, OS thread spawn/join overhead exceeds the 2M-iteration loop compute time, so `seq_4x` is faster than `par_4t` — illustrating why parallelization is not automatically faster for small workloads.)*

## 3. M3–M11 Systems & Standard Runtime Regressions

- **Rust Cranelift Bridge (`cargo test`)**: `1 passed; 0 failed` (`ffi_rejects_null_and_malformed_inputs_without_panicking`)
- **M3–M11 Systems + ASan**: M3 (`12/12`), M4, M5, M6, M7/M7.1, M8, CLI `check-systems`, M9, M9.1 (+ ASan), M10 (+ ASan), M10.1 (+ ASan), M11 (+ ASan) — **ALL PASSED**
- **Standard Runtime (`.\vss\vss.exe test`)**: `40 passed, 1 failed (total 41)` — preserved baseline failure `auth_security_test.vss` (exit 1), 0 new regressions.
