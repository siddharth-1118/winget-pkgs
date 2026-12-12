# M8 Memory Safety Verification — Final Report

**Milestone:** M8 — Memory Safety Verification  
**Branch:** `update-VSS.VSS-3.4.0`

## 1. Confirmed Defects Found & Fixed in M8
1. **Moving non-Copy data out of an `edit` reference (`make t: Text = *r_edit`):**
   - *Fix:* `vss/src/systems/borrow.c` (`check_operand_borrow`) now rejects `VSS_MIR_OP_MOVE` on dereferenced `edit` references with `E0316`.
2. **Static constant array out-of-bounds / negative indexing (`[T; N]`):**
   - *Fix:* `vss/src/systems/type_check.c` (`VSS_EXPR_ITEM_ACCESS`) now checks constant integer indices (including negative `-N`) against `array.len` and emits `E0215`.
3. **Unused MIR CFG Validator (`vss_mir_cfg_validate`):**
   - *Fix:* `vss/src/systems/borrow.c` (`vss_borrow_check_function`) now invokes `vss_mir_cfg_validate(fn, &cfg)` and emits `E0400` on malformed CFGs.

## 2. Verification Summary
- **M3–M8 C Test Suites:** All 6 suites (`m3.exe`–`m8.exe`) compiled with `/std:c11 /W3` and exited `0`.
- **AddressSanitizer (`m8_asan.exe`):** Compiled with `/fsanitize=address` and exited `0` with zero sanitizer errors.
- **CLI Integration (`vss\vss.exe check-systems`):** `valid_systems.vss` (exit `0`), `invalid_systems.vss` (exit `1`, `E0207`), `m7_lifetimes.vss` (exit `0`).
- **Standard Regression (`.\vss\vss.exe test`):** `40 passed, 1 failed (total 41)` — only `auth_security_test.vss` (`Table not found` in `execute_params()`), unchanged from M1 baseline.
