# M7.1 Test & Verification Report

**Date:** 2026-12-12  
**Binary Under Test:** `vss\vss.exe` (rebuilt via `nmake /f Makefile.win`)

---

## 1. C-Level Systems Test Suites (M3–M7 + M7.1)

| Suite | File | Exit Code | Result |
|---|---|---|---|
| **M3** | `tests/c_systems_type_tests.c` | `0` | **12 / 12 PASSED** |
| **M4** | `tests/c_systems_m4_integration_tests.c` | `0` | **All 4 groups PASSED** |
| **M5** | `tests/c_systems_m5_mir_ownership_tests.c` | `0` | **All 7 groups PASSED** |
| **M6** | `tests/c_systems_m6_borrow_tests.c` | `0` | **All 6 groups PASSED** |
| **M7 + M7.1** | `tests/c_systems_m7_lifetime_tests.c` | `0` | **All 5 groups PASSED** |

### New M7.1 C Tests (`test_m7_1_soundness_remediation`)
- Moved `edit` ref `r1 -> r2`, write `*r1 = 20` -> `E0301` (rejected).
- Moved `edit` ref `r1 -> r2`, write `*r2 = 30` -> valid.
- Multi-hop move `r1 -> r2 -> r3`, write `*r2` -> `E0301`.
- Branch-dependent maybe-move `when flag { make r2 = r1 }`, write `*r1` -> `E0301`.
- Reassignment `r1 = edit y; *r1 = 50; *r2 = 60` -> valid.
- Direct MIR `dst->proj_count > 0` provenance preservation (`holder.r1 = view x; holder.r2 = view y; x = 99`) -> `E0314`.
- `leave` and `skip` inside `during` loop emit `STMT_DROP` before `TERM_GOTO` to `exit_bb` and `header_bb`.
- `view Text` reads via `say *r; say *r` -> valid; moving out `make t: Text = *r` -> `E0312`.

---

## 2. Adversarial Tests (24 Cases via `vss\vss.exe check-systems`)

- **Tests 01–20, 22, 24, 25:** All passed/rejected with expected diagnostics (`E0301`, `E0310`, `E0311`, `E0312`, `E0314`, `E0315`, `E0320`).
- **Test 21 (Previously Unsound):** `make r2: edit i64 = r1; *r1 = 20; *r2 = 30` now fails with exit code `1` and `E0301: Use of moved value 'r1'`.
- **Tests 08, 17, 26:** Spurious `E0312` on `say *r` (`view Text`) eliminated.

---

## 3. CLI & Standard Profile Regression

- `vss\vss.exe check-systems tests/systems/valid_systems.vss`: exit `0`.
- `vss\vss.exe check-systems tests/systems/invalid_systems.vss`: exit `1` (`E0207`).
- `vss\vss.exe check-systems tests/systems/m7_lifetimes.vss`: exit `0`.
- `.\vss\vss.exe test`: **40 passed, 1 failed (total 41)** — only `auth_security_test.vss` (`Table not found` in `execute_params()`), unchanged from M1 baseline.
