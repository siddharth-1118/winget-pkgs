# M8 Memory Safety Verification — Final Report

**Milestone:** M8 — Memory Safety Verification  
**Workstream B (Systems):** `update-VSS.VSS-3.4.0`  
**Workstream A (Standard Runtime):** `.pr_worktree_improve` (`feat/generator-iteration-and-lifecycle`, `d4beff2db7e`)

## 1. Confirmed Defects Found & Fixed in M8
1. **Moving non-Copy data out of an `edit` reference (`make t: Text = *r_edit`):**
   - *Fix:* `vss/src/systems/borrow.c` (`check_operand_borrow`) rejects `VSS_MIR_OP_MOVE` on dereferenced `edit` references with `E0316`.
2. **Duplicate `DEREF` projection on `(*r_edit).field` in MIR lowering:**
   - *Fix:* `vss/src/systems/mir_builder.c` (`VSS_EXPR_FIELD_ACCESS`) now resolves the base place's type through `p.projections` before auto-dereferencing, preventing double-`DEREF` on `(*r_edit).label` and enabling accurate `E0316` checks.
3. **Static constant array out-of-bounds / negative indexing (`[T; N]`):**
   - *Fix:* `vss/src/systems/type_check.c` (`VSS_EXPR_ITEM_ACCESS`) checks constant integer indices (including negative `-N`) against `array.len` and emits `E0215`.
4. **Unused MIR CFG Validator (`vss_mir_cfg_validate`):**
   - *Fix:* `vss/src/systems/borrow.c` (`vss_borrow_check_function`) invokes `vss_mir_cfg_validate(fn, &cfg)` and emits `E0400` on malformed CFGs.
5. **Workstream A Thread-Local Generator Cleanup & Allocation Guard:**
   - *Fix:* Added `vss_generator_cleanup_thread()` in `.pr_worktree_improve` (`vss/include/vm.h`, `vss/src/builtins.c`, `vss/src/vm.c`) on top-level VM exits, plus `realloc` NULL check in `gen_map_set`.

## 2. Verification Summary (Strictly Separated by Workstream)

### Workstream B — Systems Profile (`e:\projects\vss-language`)
- **M3–M7 C Test Suites:** `c_sys_m3.exe`, `c_sys_m4.exe`, `c_sys_m5.exe`, `c_sys_m6.exe`, `c_sys_m7.exe` compiled with `/std:c11 /W3` and exited `0`.
- **M8 Adversarial & Phase 7 Suite (ASan):** `c_sys_m8_asan.exe` compiled with `/fsanitize=address` and exited `0` with zero sanitizer errors.
- **CLI Integration (`vss\vss.exe check-systems`):** `valid_systems.vss` (exit `0`), `m7_lifetimes.vss` (exit `0`), `invalid_systems.vss` (exit `1`, `E0207`).
- **Root Standard Regression (`.\vss\vss.exe test`):** `40 passed, 1 failed (total 41)` — only `auth_security_test.vss` (unchanged from M1 baseline).

### Workstream A — Standard Runtime & Generator Safety (`.pr_worktree_improve`)
- **ASan C Suites:** `c_gen_asan.exe` (`3/3 PASS`), `c_mem_asan.exe` (`3/3 PASS`), `c_pqc_asan.exe` (`4/4 PASS`), exit `0`, zero ASan errors.
- **Generator VSS Suite:** `.\vss\vss.exe run tests\generator_iteration_test.vss` (`9/9` sections PASS, exit `0`).
- **Standard Test Suite:** `.\vss\vss.exe test` -> `31 passed, 7 failed (total 38)` (all 12 `.github/workflows/vss_ci.yml` scripts PASS; 7 failures require untracked local assets absent from `vss/main`).
