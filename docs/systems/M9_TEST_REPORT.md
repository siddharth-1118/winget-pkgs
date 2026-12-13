# M9 Test & Benchmark Report

**Milestone:** M9 — Native Compilation Backend Foundation (Cranelift `0.138.1`)  
**Host Target:** `x86_64-pc-windows-msvc`

---

## 1. Native Backend C & Execution Tests (`tests/c_systems_m9_native_tests.c`)
- **Backend Abstraction & Target Parsing:** Verified `vss_backend_get("cranelift")`, `vss_backend_cranelift_version()` (`cranelift-0.138.1`), host detection, `linux-x64` target parsing, and `E0705` rejection on invalid target triples.
- **Object Emission & Native Execution (`m9_test_suite_native.exe`):**
  - Compiled `ret_int`, `ret_bool`, `ret_float`, `arith`, `cmp_branch`, `loop_sum`, `cast_and_ref`, `div_fn`, and `__main__` to a 1098-byte Windows COFF `.obj` AND verified Linux ELF (`\x7fELF`) object emission.
  - Linked `m9_test_suite.obj` with `tests/vss_native_rt.c` via MSVC `cl.exe` and executed `m9_test_suite_native.exe`: output `42`, `yes`, `3.5`, `18`, `100`, `55`, `12`, `5` (exit `0`).
- **Safety & Diagnostics:** Verified overwrite guard (`E0704`), mandatory borrow/ownership enforcement (`E0301`), unsupported aggregate/text diagnostics (`E0701`/`E0702`), invalid MIR CFG rejection (`TERM_NONE` -> `E0702`), and clean failure cleanup.

---

## 2. Differential Testing (`tests/m9_differential_and_bench.ps1`)
Comparing `vss\vss.exe run` (Standard VM reference) vs. `vss\vss.exe compile-native` + MSVC link + native execution:

| Case | VM Exit | Native Exit | Output (VM == Native) | Status |
|---|---|---|---|---|
| `int_const_and_arith` | `0` | `0` | `54` | **PASS** |
| `bool_and_cmp` | `0` | `0` | `yes, no` | **PASS** |
| `float_arith` | `0` | `0` | `4.75` | **PASS** |
| `branches_and_loops` | `0` | `0` | `110` | **PASS** |
| `multi_fn_and_recursion` | `0` | `0` | `111` | **PASS** |
| `div_by_zero_semantics` | `1` | `-1073741795` | Both trap on div-by-zero | **PASS** |

*Discrepancy Note:* Systems `task` signatures require explicit `i64`/`f64`/`Bool` annotations (`E0205`), which Standard `semantic.c` does not accept (`number`/`boolean` expected). The differential harness strips Systems-only type annotations for the reference VM copy while compiling the unmodified Systems source natively.

---

## 3. Baseline Benchmark (`run_bench(200000)` — Loop + Branches + Calls)
- **Workload Output:** `50000400000` (VM `5.00004e+10` == Native `50000400000`)
- **Native Compile Time (`vss compile-native`):** `60.99 ms`
- **Emitted Object Size:** `449 bytes`
- **Native Execution Time (with `opt_level="none"` + process spawn):** `162.63 ms`
- **Reference VM Execution Time:** `74.24 ms`

---

## 4. Regression Suites (Separated by Profile)

### Systems Profile Suites
- `c_sys_m3.exe` (M3 Type System, 12/12): **PASS** (exit `0`)
- `c_sys_m4.exe` (M4 Integration): **PASS** (exit `0`)
- `c_sys_m5.exe` (M5 MIR & Ownership): **PASS** (exit `0`)
- `c_sys_m6.exe` (M6 Borrow Checker): **PASS** (exit `0`)
- `c_sys_m7.exe` (M7 Lifetimes/NLL/M7.1): **PASS** (exit `0`)
- `c_sys_m8.exe` (M8 Memory Safety): **PASS** (exit `0`)
- `c_sys_m9.exe` (M9 Cranelift Backend): **PASS** (exit `0`)
- `vss\vss.exe check-systems` (`valid_systems.vss`, `m7_lifetimes.vss`): **PASS** (exit `0`)

### Standard Runtime Suite
- `.\vss\vss.exe test`: **40 passed, 1 failed (total 41)** — only `auth_security_test.vss` failed (known pre-existing M1 baseline failure; zero new regressions).
