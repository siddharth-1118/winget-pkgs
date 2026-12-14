# M10 Test Report

All tests below were executed after the final M10 code changes (`layout.c`, `mir_builder.c`, `type.c`, `backend.c`, `cranelift_bridge/src/lib.rs`, `tests/vss_native_rt.c`).

## 1. M10 Aggregate, Text, Projection & Drop Tests

- **`c_sys_m10.exe`** (`tests/c_systems_m10_aggregate_tests.c`, `/O2`): **PASSED**
  - `[PASS] M10 Data Layout: Text(24/8), Tuple(0,8,16->24), Array(stride 16->48), Option[Text](0,8->32)`
  - `[PASS] M10 Aggregate, Text, Projection & Drop Module emitted to m10_suite.obj`
  - `[PASS] M10 Safety & Unsupported Rejections: E0301 UAM, E0316 edit field move, E0701 Slice[T]`
- **`c_sys_m10_asan.exe`** (`tests/c_systems_m10_aggregate_tests.c`, `/O1 /fsanitize=address`): **PASSED** (0 ASan errors)
- **`m10_native_verifier_asan.exe`** (`tests/m10_native_verifier.c` linked with `m10_suite.obj`, `/O1 /fsanitize=address`): **PASSED** (0 ASan errors)
  - `[PASS] M10 Native Verifier: Text ABI/drop (incl 4KB), [T;N] + bounds, Shape/Outer/edit proj, Tuple, Option[Text], Choices, branch/early drops`
  - `m10_native_verifier_asan.exe --trap-oob`: trapped as expected, exit code `-1073741795` (`0xC000001D`)
  - `m10_native_verifier_asan.exe --trap-neg-oob`: trapped as expected, exit code `-1073741795` (`0xC000001D`)

## 2. M3–M9.1 Systems Regression Suites

- **M3** (`c_sys_m3.exe`): 12/12 test suites **PASSED**
- **M4** (`c_sys_m4.exe`): **PASSED**
- **M5** (`c_sys_m5.exe`): **PASSED**
- **M6** (`c_sys_m6.exe`): **PASSED**
- **M7 / M7.1** (`c_sys_m7.exe`): **PASSED**
- **M8** (`c_sys_m8.exe`): **PASSED**
- **CLI `check-systems`**: `tests/systems/valid_systems.vss` and `tests/systems/m7_lifetimes.vss` **PASSED**
- **M9** (`c_sys_m9.exe`, `m9_test_suite_native.exe`, `vss.exe target-info`): **PASSED**
- **M9.1** (`c_sys_m9_1.exe`, `c_sys_m9_1_asan.exe`, `m9_1_native_verifier.exe`, trap checks): **PASSED**
- **Rust Cranelift Bridge (`cargo test`)**: `1 passed; 0 failed` (`ffi_rejects_null_and_malformed_inputs_without_panicking`)
- **M9.1 Oracle Differential & Split Benchmark (`tests/m9_1_bench_and_diff.ps1`)**: **PASSED**
  - 3/3 unmodified Systems oracle differential tests passed
  - Split benchmark (5 runs): Frontend+TypeCheck median `0.219 ms`, MIR+Safety `0.189 ms`, Cranelift+ObjEmit `3.638 ms`, Native total `13.29 ms` vs VM total `332.12 ms`

## 3. Standard Runtime Regression Suite

- **`.\vss\vss.exe test`**: `40 passed, 1 failed (total 41)`
  - Known baseline failure preserved: `FAIL auth_security_test.vss (exit 1, 231.3 ms)`
  - Zero new Standard runtime regressions.
