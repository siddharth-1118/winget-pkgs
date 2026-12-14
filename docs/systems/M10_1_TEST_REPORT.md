# M10.1 Test Report

All suites below were executed after the final M10.1 source edits (`layout.c`, `lib.rs`, `ownership.c`, `backend.c`, `tests/vss_native_rt.c`).

## 1. M10.1 Reliability, Drop Instrumentation & OOM Tests

- **`c_sys_m10_1.exe`** (`tests/c_systems_m10_1_audit_tests.c`, `/O2`): **PASSED**
  - `[PASS] M10.1 Layout Overflow Guards: align_up saturation & array mul overflow rejected`
  - `[PASS] M10.1 Rejections: None, Result (E0701), static OOB (E0215), partial move (E0304)`
  - `[PASS] M10.1 Module emitted to m10_1_suite.obj + 10x repeated compile stress`
- **`c_sys_m10_1_asan.exe`** (`tests/c_systems_m10_1_audit_tests.c`, `/O1 /fsanitize=address`): **PASSED** (0 ASan errors)
- **`m10_1_native_verifier_asan.exe`** (`tests/m10_1_native_verifier.c` + `m10_1_suite.obj`, `/O1 /fsanitize=address`): **PASSED** (0 ASan errors)
  - Exact drop instrumentation (`alloc_count == drop_count`): empty Text (1/1), 8KB Text (1/1), multi-Text aggregate (8/8), 10-iteration loop + branch move (10/10), multi-aggregate ABI (3/3), `[Text; 2]` (2/2).
  - Deterministic OOM injection: 1st alloc (0/0), 2nd alloc (1/1), 5th alloc (4/4), callee OOM (1/1), `sret` OOM (0/0 + zeroed `sret`).
  - `m10_1_native_verifier_asan.exe --trap-oob`: trapped, exit code `-1073741795` (`0xC000001D`).
  - `m10_1_native_verifier_asan.exe --trap-neg-oob`: trapped, exit code `-1073741795` (`0xC000001D`).

## 2. M3–M10 Systems Regression Suites

- **M3** (`c_sys_m3.exe`): 12/12 **PASSED**
- **M4** (`c_sys_m4.exe`): **PASSED**
- **M5** (`c_sys_m5.exe`): **PASSED**
- **M6** (`c_sys_m6.exe`): **PASSED**
- **M7 / M7.1** (`c_sys_m7.exe`): **PASSED**
- **M8** (`c_sys_m8.exe`): **PASSED**
- **CLI `check-systems`**: `tests/systems/valid_systems.vss` and `tests/systems/m7_lifetimes.vss` **PASSED**
- **M9** (`c_sys_m9.exe`, `m9_test_suite_native.exe`, `vss.exe target-info`): **PASSED**
- **M9.1** (`c_sys_m9_1.exe`, `c_sys_m9_1_asan.exe`, `m9_1_native_verifier.exe`, trap checks): **PASSED**
- **M10** (`c_sys_m10.exe`, `c_sys_m10_asan.exe`, `m10_native_verifier_asan.exe`, trap checks): **PASSED**
- **Rust Cranelift Bridge (`cargo test`)**: `1 passed; 0 failed` (`ffi_rejects_null_and_malformed_inputs_without_panicking`)
- **M10.1 Corrected Benchmark (`tests/m10_1_bench.ps1`)**: **PASSED** (output equality `500120`).

## 3. Standard Runtime Regression Suite

- **`.\vss\vss.exe test`**: `40 passed, 1 failed (total 41)`
  - Known baseline failure preserved: `FAIL auth_security_test.vss (exit 1, 345.4 ms)`
  - Zero new Standard runtime regressions.
