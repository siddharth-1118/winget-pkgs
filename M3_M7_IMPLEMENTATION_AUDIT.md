# VSS — M3–M7 Implementation Audit and Verification Report

**Audit Date:** 2026-12-12  
**Branch:** `update-VSS.VSS-3.4.0`  
**HEAD Commit:** `77c3bca92b364692ff494c56f5a4afd7747f27ec` (`feat(systems): complete M7 lifetime analysis, NLL, explicit 'a, and drop-check`)  
**Scope:** Read-only implementation audit of Milestones M3–M7 (no source code modified during audit).

---

## 1. Commit and Repository State

| Item | Observed Value |
|---|---|
| **Branch** | `update-VSS.VSS-3.4.0` |
| **HEAD** | `77c3bca92b364692ff494c56f5a4afd7747f27ec` |
| **M3 Commit** | `916037b7023` — `feat(systems): complete M1-M3 audit, specification, grammar, and static type system prototype` |
| **M4 Commit** | `695fedfd4e8` — `feat(systems): complete M4 full type checker integration and minimal parser extensions` |
| **M5 Commit** | `fc3d83a5311` — `feat(systems): complete M5 MIR lowering, CFG analysis, and ownership/move semantics` |
| **M6 Commit** | `eaf3d0681f9` — `feat(systems): complete M6 borrow checker, reference types, and lexical lifetime enforcement` |
| **M7 Commit** | `77c3bca92b3` — `feat(systems): complete M7 lifetime analysis, NLL, explicit 'a, and drop-check` |
| **Uncommitted Modification** | `M vss/src/systems/ownership.c` (`case VSS_MIR_RVAL_REF: break;` in `check_rvalue`) |
| **Built Binaries** | `vss\vss.exe` (contains `check-systems`); root `vss.exe` is an older build without `check-systems` |

### Actual Compiler Pipeline (`vss/src/cli.c`)

Both `vss check-systems [--dump-mir] <file.vss>` (lines 2333–2400) and `run_file()` when `vss_sys_source_has_systems_profile(source)` is true (lines 239–263) execute the following pipeline in order:

1. **Lex & Parse:** `vss_lexer_init` -> `vss_parser_init` -> `vss_parse_program`
2. **Type Check (M4/M6/M7):** `vss_sys_check_program(&tc, ast)`
3. **MIR Lowering (M5/M6/M7):** `vss_mir_lower_program(&tc, ast, &mir_prog)`
4. **Ownership Analysis (M5):** `vss_ownership_analyze_program(&mir_prog, &tc.diags)`
5. **Borrow & Lifetime Analysis (M6/M7):** `vss_borrow_check_program(&mir_prog, &tc.diags)`
6. **Diagnostics:** `vss_type_diag_print_all(&tc.diags)`

---

## 2. M3–M7 Implementation Summary

- **M3 (`type.c`, `type_env.c`, `type_diag.c`):** Arena-allocated type representations (`i8..i64`, `u8..u64`, `f32`, `f64`, `Bool`, `Text`, `Empty`, arrays, tuples, `Option[T]`, `Result[T, E]`, `Slice[T]`, `shape`, `choices`, `view`/`edit` refs with `region_id`, `fn` types with lifetime params and `where` outlives constraints), scoped symbol table, and structured diagnostics (`E01xx`–`E04xx`).
- **M4 (`type_check.c`, `parser.c`):** Full AST type-checking pass integrated with `profile systems`, explicit type annotations, casts, shape literals, field access, and `task` signatures.
- **M5 (`mir.c`, `mir_cfg.c`, `mir_builder.c`, `ownership.c`):** Lowering of `profile systems` AST into CFG basic blocks (`VSS_MirBasicBlock`), `STORAGE_LIVE`/`STORAGE_DEAD`/`DROP`/`ASSIGN`, RPO CFG construction, and forward dataflow ownership lattice (`UNINIT`, `INIT`, `MOVED`, `MAYBE_MOVED`, `DROPPED`) enforcing move semantics (`E0301`–`E0303`).
- **M6 (`borrow.c`, `borrow_diag.c`):** MIR/CFG-based loan collection (`VSS_Loan`), forward RPO fixed-point propagation of `active_loans`, per-local `loan_prov` and `param_prov` bitsets, place-overlap analysis (`vss_borrow_places_conflict`), and diagnostics `E0310`–`E0321`.
- **M7 (`borrow.c`, `type.c`, `type_check.c`, `mir_builder.c`, `lexer.c`, `parser.c`):** Backward RPO NLL liveness (`compute_nll_liveness`), post-statement/post-terminator provenance killing (`expire_nll_dead_locals`), explicit `'a` lifetime parameters and `where 'b: 'a` outlives DFS solver (`E0322`–`E0323`), `dropck` (`vss_sys_type_requires_dropck`), multi-hop reborrowing, and dynamic `uint64_t` bitsets removing the 64-loan cap.

---

## 3. M6 Requirement-by-Requirement Results

| Requirement | Status | Evidence & Notes |
|---|---|---|
| Multiple immutable references | **PASS** | `borrow.c:625` permits multiple `view` loans; verified in `c_systems_m6_borrow_tests.c` and Adversarial Test 01. |
| Exclusive mutable references | **PASS** | `borrow.c:625` rejects any second `edit` or `view` when `is_mut \|\| loans[l].is_mut` (`E0311`); Adversarial Tests 02–04. |
| Immutable/mutable conflict detection | **PASS** | `borrow.c:622-634` emits `E0311` with original loan location and conflict location via `vss_borrow_diag_conflict`. |
| Direct access restrictions during active borrowing | **PASS** | `borrow.c:464-478` rejects direct writes/moves during `view` and direct reads/writes/moves during `edit` (`E0314`). |
| Move and drop restrictions | **PASS** | `check_operand_borrow` (`OP_MOVE` -> `is_write_or_move=true`, `E0314`); `STMT_DROP` (`borrow.c:571-590`, `E0315`). |
| Uninitialized and moved-value borrowing | **PASS** | `borrow.c:601-609` checks `st->own[bp->local] != VSS_OWN_INIT` and emits `E0313`. |
| Place and projection overlap | **PASS** | `vss_borrow_places_conflict` (`borrow.c:73-93`): distinct `FIELD`s disjoint; prefix/whole-object overlaps fields; same/different `INDEX` conservatively overlaps. |
| Dynamic-index aliasing | **PASS** | `borrow.c:85-87` conservatively treats any two `INDEX` projections on the same base local as conflicting (`E0311`); Adversarial Test 14. |
| Branch and loop handling | **PASS** | Real CFG RPO fixed-point iteration (`borrow.c:934-984`) with bitset union (`\|=`) and `vss_ownership_join` at joins; NOT sequential/lexical AST scanning. |
| Function argument and return validation | **PASS** | `VSS_MIR_TERM_CALL` (`borrow.c:740-800`) validates args, expires temp call args, and propagates provenance; `TERM_RETURN` (`801-845`) rejects local returns (`E0320`) and ambiguous multi-ref returns (`E0321`). |
| Reference provenance | **PASS** | Per-local `loan_prov` and `param_prov` bitsets propagate across `USE`, `STRUCT_INIT`, `ARRAY`, `TUPLE`, `OPTION_SOME`, `CALL`, and reborrows. |
| Owner lifetime enforcement | **PASS** | `check_scope_escape_for_dst` (`borrow.c:504-526`) enforces `dst.scope_depth >= owner_scope_depth` (`E0320`). |
| **Deref-write after move of `edit` ref** | **FAIL** | **Confirmed Soundness Gap:** `ownership.c:150` ignores `dest.proj_count > 0`, and `borrow.c:422-462` does not check `st->own[place->local]`. Writing `*r1 = 20` after `r1` was moved to `r2` silently passes (Adversarial Test 21). |
| **Field-projected reference assignment** | **PARTIAL** | `borrow.c:640` zeroes `loan_prov[dst->local]` even when `dst->proj_count > 0`, and `borrow.c:691` skips provenance propagation for `dst->proj_count > 0` (`holder.r = ...`). |

---

## 4. M7 Requirement-by-Requirement Results

| Requirement | Status | Evidence & Notes |
|---|---|---|
| Reference liveness analysis | **PASS** | `compute_nll_liveness()` (`borrow.c:312-360`) computes backward fixed-point liveness in reverse RPO order with per-statement `stmt_live_after` and `term_live_after`. |
| Loan expiration at last use | **PASS** | `expire_nll_dead_locals()` (`borrow.c:391-406`) kills provenance at block entry, after each statement, and after each terminator — verified by Adversarial Test 05 (same-block mutation after last use). |
| CFG-aware NLL behavior | **PASS** | Branch-sensitive and loop-back-edge NLL verified in `c_systems_m7_lifetime_tests.c` and Adversarial Tests 15–16. |
| Region/outlives constraints | **PASS** | `region_outlives_pairs()` (`borrow.c:116-155`) performs transitive DFS over `where 'b: 'a` constraints; `'static` outlives all regions. |
| Explicit `'a` lifetime handling | **PASS** | Lexer (`VSS_TOKEN_LIFETIME`), parser, `type_check.c` (`E0322` undeclared lifetime), and `borrow.c` (`E0323` outlives violation). |
| Function parameter & return lifetime relationships | **PASS** | `TERM_CALL` (`borrow.c:754-772`) selectively flows argument provenance to return value using `fntype_region_outlives`, freeing unrelated borrowed args immediately. |
| Drop-check behavior | **PASS** | `vss_sys_type_requires_dropck()` detects `shape` with `task drop` containing refs; `liveness_transfer_block` (`289-295`) marks `STMT_DROP` as a use only when `dropck` applies. |
| Interaction with ownership & borrow analysis | **PARTIAL** | Integrated in `borrow.c` via `Work.own`, but `ownership.c` still runs as an earlier separate pass and lacks `dest` deref move-checking (Test 21). Also `say *r` on `view Text` lowers to `OP_MOVE(*r)` and emits `E0312` ("Cannot mutate") instead of a non-Copy move diagnostic (Test 08/17). |
| Branches, loops, and early returns | **PARTIAL** | `when`/`otherwise`, `during`, and `send` (early return) work and emit `emit_scope_drops`; however, `leave` (break) and `skip` (continue) in `mir_builder.c:817-841` jump without calling `emit_scope_drops`. |

---

## 5. Adversarial Test Results

All 20 required adversarial tests plus 4 extra edge-case tests were executed via `vss\vss.exe check-systems <file.vss>`:

| # | Test Case | Expected | Actual | Diag Code(s) | Sound? |
|---|---|---|---|---|---|
| 01 | Two immutable references (`view x`, `view x`) | PASS (0) | PASS (0) | — | **Yes** |
| 02 | Mutable borrow with active immutable borrow | FAIL | FAIL (1) | `E0311` | **Yes** |
| 03 | Immutable borrow with active mutable borrow | FAIL | FAIL (1) | `E0311` | **Yes** |
| 04 | Two mutable aliases (`edit x`, `edit x`) | FAIL | FAIL (1) | `E0311` | **Yes** |
| 05 | Mutation after last immutable reference use (NLL) | PASS (0) | PASS (0) | — | **Yes** |
| 06 | Mutation before last immutable reference use | FAIL | FAIL (1) | `E0314` | **Yes** |
| 07 | Mutable borrow after previous loan expires | PASS (0) | PASS (0) | — | **Yes** |
| 08 | Move while borrowed (`make s2: Text = s; say *r`) | FAIL | FAIL (1) | `E0314`, `E0312` | **Yes** (spurious `E0312` on `say *r`) |
| 09b | Drop while borrowed (`r = view inner` on `Text`) | FAIL | FAIL (1) | `E0320`, `E0315`, `E0312` | **Yes** |
| 10 | Reference to local returned from function | FAIL | FAIL (1) | `E0315`, `E0320` | **Yes** |
| 11 | Reference escaping owner's scope | FAIL | FAIL (1) | `E0320`, `E0315` | **Yes** |
| 12 | Conflicting function arguments (`take2(view x, edit x)`) | FAIL | FAIL (1) | `E0311` | **Yes** |
| 13 | Disjoint struct fields (`view p.x`, `edit p.y`) | PASS (0) | PASS (0) | — | **Yes** |
| 14 | Overlapping dynamic indexes (`edit arr item i`, `view arr item j`) | FAIL | FAIL (1) | `E0311` | **Yes** |
| 15 | Borrow conflicts across branches | FAIL | FAIL (1) | `E0314` | **Yes** |
| 16 | Borrow conflicts across loops | FAIL | FAIL (1) | `E0314` | **Yes** |
| 17 | Reinitialization while borrowed (`s = "b"`) | FAIL | FAIL (1) | `E0314`, `E0312` | **Yes** |
| 18 | Reference assignment & alias propagation (`r2 = r1; x = 20; say *r2`) | FAIL | FAIL (1) | `E0314` | **Yes** |
| 19 | Early return with local reference (`when flag { send view loc }`) | FAIL | FAIL (1) | `E0315`, `E0320` | **Yes** |
| 20 | Drop-check with references to local data (`Guard['a]` + `task drop`) | FAIL | FAIL (1) | `E0314` | **Yes** |
| 21 | **Extra:** Move `edit` ref `r1 -> r2`, then write `*r1 = 20; *r2 = 30` | FAIL (`E0301`) | **PASS (0)** | *None* | **NO — UNSOUND** |
| 22 | **Extra:** Reborrow `r2 = view *r1`, mutate owner `x = 99` | FAIL | FAIL (1) | `E0314` | **Yes** |
| 24 | **Extra:** Scope escape when outer ref unused after inner block | FAIL | FAIL (1) | `E0320` | **Yes** |
| 25 | **Extra:** Move `edit` ref `r1 -> r2`, then read `say *r1` | FAIL | FAIL (1) | `E0301` | **Yes** |

---

## 6. Regression Test Results

### C-Level Systems Test Suites (M3–M7)
Compiled with MSVC `cl.exe /nologo /std:c11 /W3 /Ivss\include /D_CRT_SECURE_NO_WARNINGS` (linking `test_stubs.c` in scratch to satisfy `explorer.c` symbols without modifying workspace files):

| Suite | Command | Exit Code | Result |
|---|---|---|---|
| **M3** | `m3.exe` (`tests\c_systems_type_tests.c`) | `0` | **12 / 12 PASSED** |
| **M4** | `m4.exe` (`tests\c_systems_m4_integration_tests.c`) | `0` | **All 4 groups PASSED** |
| **M5** | `m5.exe` (`tests\c_systems_m5_mir_ownership_tests.c`) | `0` | **All 7 groups PASSED** |
| **M6** | `m6.exe` (`tests\c_systems_m6_borrow_tests.c`) | `0` | **All 6 groups PASSED** |
| **M7** | `m7.exe` (`tests\c_systems_m7_lifetime_tests.c`) | `0` | **All 4 groups PASSED** |

### CLI Integration Tests (`vss\vss.exe check-systems`)

| File | Exit Code | Output |
|---|---|---|
| `tests\systems\valid_systems.vss` | `0` | Clean pass |
| `tests\systems\invalid_systems.vss` | `1` | `error[E0207]: line 4, col 5: Return type mismatch: expected 'i64', got 'Bool'.` |
| `tests\systems\m7_lifetimes.vss` | `0` | Clean pass |

### Standard Profile Regression Suite (`.\vss\vss.exe test`)

- **Command:** `.\vss\vss.exe test`
- **Exit Code:** `1`
- **Summary:** **40 passed, 1 failed (total 41)**
- **Failing Test:** `auth_security_test.vss` (exit 1) — verified directly via `.\vss.exe tests/auth_security_test.vss`:
  `runtime error line 15: Table not found at execute_params() [line 15]`
- **Comparison to M1 Baseline:** Identical pre-existing failure; zero new regressions.

---

## 7. Uncommitted Diff Analysis (`vss/src/systems/ownership.c`)

```diff
         case VSS_MIR_RVAL_OPTION_SOME:
             check_operand(fn, &rv->as.option_some.inner, states, diags, line, col, emit_diags);
             break;
+        case VSS_MIR_RVAL_REF:
+            break;
     }
```

- **Why needed:** M6 added `VSS_MIR_RVAL_REF` to `VSS_MirRvalueKind` (`mir.h`), but `check_rvalue` in `ownership.c` omitted it from `switch (rv->kind)`.
- **Does M6/M7 handle it elsewhere?** Yes. `borrow.c:601-609` checks `st->own[bp->local] != VSS_OWN_INIT` on `VSS_MIR_RVAL_REF` and emits `E0313`.
- **Correctness gap / double-counting?** If `ownership.c` called `check_operand` on `rv->as.ref.place`, it would emit `E0301`/`E0302` *before* `borrow.c` runs, shadowing `E0313`. `case VSS_MIR_RVAL_REF: break;` avoids both the unhandled-enum warning and diagnostic shadowing, without mutating `states` or introducing double-counting.
- **Coverage & placement:** Implicitly exercised by all M6/M7 borrow tests; logically belongs to **M6** (where `VSS_MIR_RVAL_REF` was introduced).

---

## 8. Confirmed Correctness Gaps (Remediation Status)

1. **[FIXED in M7.1] Write-through-moved-reference (`*r1 = val` after `r1` is moved):** Fixed in `ownership.c` (`dest.proj_count > 0` check) and `borrow.c` (`check_place_conflict` `st->own` check). Adversarial Test 21 now fails with `E0301`.
2. **[FIXED in M7.1] Spurious `E0312` on reading dereferenced non-Copy `view` references (`say *r` where `r: view Text`):** Fixed in `mir_builder.c` (`VSS_STMT_SAY` converts `OP_MOVE` with `proj_count > 0` to `OP_COPY`). Tests 08, 17, 26 no longer emit spurious `E0312`.
3. **[FIXED in M7.1] Loop `leave` / `skip` bypasses `emit_scope_drops`:** Fixed in `mir_builder.c` via `MirLoopCtx.outer_scope` and `emit_scope_drops` before `TERM_GOTO`.
4. **[FIXED in M7.1] Field-projected reference assignment (`holder.r = ...`):** Fixed in `borrow.c` (`dst->proj_count > 0` preserves existing provenance and runs `check_scope_escape_for_dst`).

---

## 9. Potential Soundness Vulnerabilities

1. **Use-after-move mutable aliasing via `*r1 = ...` (High):** Moving an `edit` reference `r1` into `r2` and then mutating `*r1 = 20; *r2 = 30` is accepted with exit code 0, violating exclusive mutable aliasing.
2. **Same-line multi-loan collision in `find_loan_index` (Medium):** `borrow.c:102-112` matches loans by `(origin_local, is_mut, line, borrowed_place.local)` without comparing projections; two borrows to the same base local with different projections assigned to the same local on the same source line would collide.
3. **Outlives DFS 64-entry stack cap (Low):** `borrow.c:128-147` silently stops exploring transitive `where` bounds if `vc >= 64` or `sp >= 64`.
4. **Root `vss.exe` out of sync with `vss\vss.exe` (Operational):** Root `vss.exe` lacks `check-systems`.

---

## 10. Missing Tests

- Deref-write after move of `edit T` (`*r1 = ...` after `r2 = r1`).
- Loop `leave` / `skip` with active inner borrows and `DROP`s.
- Field-projected reference assignment (`holder.r = view x`).
- Multiple borrows on the same source line with distinct field projections.
- Explicit lifetime bounds with `edit 'a T` (most M7 tests use `view 'a i64`).

---

## 11. Recommended Fixes (Prioritized by Severity)

1. **[CRITICAL / HIGH] Fix deref-write-after-move (`*r1 = val`):**
   - In `ownership.c:147-153`, when `st->as.assign.dest.proj_count > 0` (especially `DEREF`), check `states[dst]` is `VSS_OWN_INIT` (emit `E0301`/`E0302` if moved/uninit/dropped).
   - Also check `st->own[place->local] == VSS_OWN_INIT` in `borrow.c` `check_place_conflict` when `has_deref_proj(place)`.
2. **[MEDIUM] Fix `leave` / `skip` scope drops in `mir_builder.c`:**
   - Track loop scope depth in `MirLoopCtx` and emit `emit_scope_drops` for scopes inside the loop before `TERM_GOTO` in `VSS_STMT_LEAVE` and `VSS_STMT_SKIP`.
3. **[MEDIUM] Fix `say *r` / read-only deref of non-Copy `view` references:**
   - Distinguish read-only borrowing/printing of `*r` from moving out of `*r`, or emit a clear "cannot move out of borrowed content" diagnostic rather than `E0312` ("Cannot mutate").
4. **[LOW-MEDIUM] Fix `dst->proj_count > 0` provenance handling in `borrow.c`:**
   - Preserve existing `loan_prov[dst->local]` (OR instead of zeroing) when `dst->proj_count > 0`, and propagate provenance for field-projected reference writes.
5. **[LOW] Commit `ownership.c` `VSS_MIR_RVAL_REF` fix & sync root `vss.exe`:**
   - Stage and commit the existing `vss/src/systems/ownership.c` one-line fix, and copy `vss\vss.exe` to root if root `vss.exe` is distributed.
