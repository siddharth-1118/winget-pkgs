# M9.1 Verification & Regression Test Report

## 1. Rust Bridge Unit Tests (`cargo test` in `vss/cranelift_bridge`)
- `tests::ffi_rejects_null_and_malformed_inputs_without_panicking`: **PASS** (`1 passed; 0 failed`).

## 2. M9.1 Audit, Native Verifier & ASan Suites
- `c_sys_m9_1.exe` (`tests/c_systems_m9_1_audit_tests.c`): **PASS** (C ABI adversarial safety, 15x error recovery, Linux ELF64 & macOS Mach-O64 emission, `m9_1_suite.obj` generation).
- `c_sys_m9_1_asan.exe` (`/fsanitize=address`): **PASS** (exit `0`, 0 AddressSanitizer errors).
- `m9_1_native_verifier.exe` (`tests/m9_1_native_verifier.c` linked with `m9_1_suite.obj`): **PASS** (`i8`..`u64` boundaries, `NaN`/`Inf`/`-0.0`, casts, `edit`/`view` refs & `pick_ref`, `fib_rec`/`nested_call`, 8-arg Win64 ABI).
- Trap verification:
  - `--trap-div-zero`: exit `-1073741795` (`0xC000001D`)
  - `--trap-rem-zero`: exit `-1073741795` (`0xC000001D`)
  - `--trap-min-div-neg1`: exit `-1073741675` (`0xC0000095`)
- `tests/m9_1_bench_and_diff.ps1`: **3/3 unmodified Systems oracle differential tests PASS** (`sys_i64_boundaries`, `sys_casts_and_trunc_div`, `sys_edit_ref_and_calls`) + **5-run split benchmark PASS**.

## 3. Systems & Standard Regressions (Strictly Separated)
- **Systems Profile (`M3`–`M9`):** `c_sys_m3.exe`, `c_sys_m4.exe`, `c_sys_m5.exe`, `c_sys_m6.exe`, `c_sys_m7.exe`, `c_sys_m8.exe`, `c_sys_m9.exe`, and `vss\vss.exe check-systems` (`valid_systems.vss`, `m7_lifetimes.vss`): **ALL PASS** (exit `0`).
- **Standard Runtime (`.\vss\vss.exe test`):** **40 passed, 1 failed (total 41)** — only `auth_security_test.vss` failed (unchanged M1 baseline; zero new regressions).
