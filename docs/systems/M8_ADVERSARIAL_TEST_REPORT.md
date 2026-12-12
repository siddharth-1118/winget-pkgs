# M8 Adversarial Test Report

**Test Suite:** `tests/c_systems_m8_safety_tests.c`  
**Toolchain:** MSVC `cl.exe /std:c11 /W3` + AddressSanitizer (`/fsanitize=address`)

| Category | Test Case | Expected | Actual (Exit) | Diagnostic / Check | Genuine Safety? |
|---|---|---|---|---|---|
| Ownership | Use after move (`make b = a; say a`) | FAIL | FAIL | `E0301` | **Yes** |
| Ownership | Use after drop (MIR `STMT_DROP` + use) | FAIL | FAIL | `E0302` | **Yes** |
| Ownership | Double drop (MIR `STMT_DROP` twice) | Idempotent | No double-drop | `VSS_OWN_DROPPED` | **Yes** |
| Ownership | Uninitialized local read | FAIL | FAIL | `E0302` | **Yes** |
| Ownership | Branch-dependent & loop-dependent move | FAIL | FAIL | `E0301` | **Yes** |
| Reference | Move non-Copy `Text` out of `edit Text` (`*r`) | FAIL | FAIL | `E0316` | **Yes** |
| Reference | Move non-Copy `Text` out of `view Text` (`*r`) | FAIL | FAIL | `E0312` | **Yes** |
| Reference | Read `edit Text` via `say *r; say *r` | PASS | PASS (0) | Non-consuming read | **Yes** |
| Reference | Write through moved `edit` ref (`*r1 = 2`) | FAIL | FAIL | `E0301` | **Yes** |
| Reference | Alias propagation (`r2 = r1; x = 20; say *r2`) | FAIL | FAIL | `E0314` | **Yes** |
| Reference | Return ref to local (`send view x`) | FAIL | FAIL | `E0320` | **Yes** |
| Bounds | Constant positive OOB (`arr item 3` on `[i64; 3]`) | FAIL | FAIL | `E0215` | **Yes** |
| Bounds | Constant negative index (`arr item -1` on `[i64; 3]`) | FAIL | FAIL | `E0215` | **Yes** |
| Bounds | Constant huge index (`arr item 9999999`) | FAIL | FAIL | `E0215` | **Yes** |
| Bounds | Valid in-bounds index (`arr item 2`) | PASS | PASS (0) | — | **Yes** |
| Type | Cast ref/Text to `i64` | FAIL | FAIL | `E0204` | **Yes** |
| Type | Missing struct field (`Pair { a: 1 }`) | FAIL | FAIL | `E0210` | **Yes** |
| Type | Unknown field projection (`p.missing`) | FAIL | FAIL | `E0212` | **Yes** |
| Pipeline | Invalid MIR CFG (`VSS_MIR_TERM_NONE`) | FAIL | FAIL | `E0400` (`vss_mir_cfg_validate`) | **Yes** |
| Sanitizer | Full M8 suite under MSVC ASan (`/fsanitize=address`) | PASS | PASS (0) | 0 ASan findings | **Yes** |
