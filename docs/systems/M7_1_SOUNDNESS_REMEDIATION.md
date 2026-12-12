# M7.1 Borrow Checker Soundness Remediation

**Milestone:** M7.1 (Post-M7 Soundness Remediation)  
**Branch:** `update-VSS.VSS-3.4.0`  
**Base Commit:** `77c3bca92b364692ff494c56f5a4afd7747f27ec`

---

## 1. Remediated Defects

### 1.1 Write-Through-Moved-Reference (`*r1 = val` after `r2 = r1`) — **FIXED**
- **Root Cause:** `vss/src/systems/ownership.c` (`transfer_block`, `VSS_MIR_STMT_ASSIGN`) skipped checking `st->as.assign.dest` whenever `dest.proj_count > 0`. In `vss/src/systems/borrow.c` (`check_place_conflict`), dereferenced places checked `loan_prov` mutability and reborrow conflicts, but did not verify `st->own[place->local] == VSS_OWN_INIT`.
- **Fix:**
  - In `ownership.c`: When `dest.proj_count > 0`, verify `states[dst]` is `VSS_OWN_INIT`; emit `E0301` on `MOVED`/`MAYBE_MOVED` and `E0302` on `UNINIT`/`DROPPED`.
  - In `borrow.c`: Inside `check_place_conflict` for `has_deref_proj(place)`, check `st->own[place->local] == VSS_OWN_INIT` (emitting `E0301`/`E0302` as defense-in-depth for standalone MIR borrow-checker invocations).

### 1.2 Field-Projected Reference Assignment (`dst->proj_count > 0`) — **FIXED**
- **Root Cause:** In `borrow.c` (`transfer_borrow_block`), `VSS_MIR_RVAL_REF` unconditionally zeroed `loan_prov[dst->local]` and `param_prov[dst->local]` and skipped `check_scope_escape_for_dst` when `dst->proj_count > 0`. Meanwhile, the `else` branch (`RVAL_USE`, etc.) skipped provenance propagation entirely when `dst->proj_count > 0`.
- **Fix:** Preserve existing provenance (OR instead of zeroing) when `dst->proj_count > 0`, propagate RHS provenance to `dst->local`, and run `check_scope_escape_for_dst`.

### 1.3 Loop `leave` / `skip` Scope Drops — **FIXED**
- **Root Cause:** `MirLoopCtx` in `vss/src/systems/mir_builder.c` did not record the enclosing scope outside the loop (`outer_scope`). `VSS_STMT_LEAVE` and `VSS_STMT_SKIP` emitted `TERM_GOTO` directly without calling `emit_scope_drops` for inner loop scopes.
- **Fix:** Added `MirScope *outer_scope` to `MirLoopCtx` (captured before `lower_block` in `VSS_STMT_DURING`), and walked `mb->scope` up to `mb->loop->outer_scope` calling `emit_scope_drops` before `TERM_GOTO` in `VSS_STMT_LEAVE` and `VSS_STMT_SKIP`.

### 1.4 Spurious `E0312` on Reading `view Text` (`say *r`) — **FIXED**
- **Root Cause:** `VSS_EXPR_DEREF` in `mir_builder.c` lowered `*r` via `vss_mir_op_copy_or_move`, producing `VSS_MIR_OP_MOVE` for non-Copy `Text`. `VSS_STMT_SAY` passed that `OP_MOVE` operand directly to `__say`, causing `borrow.c` to treat `say *r` as a move/write and emit `E0312`.
- **Fix:** In `mir_builder.c` (`VSS_STMT_SAY`), when `val.kind == VSS_MIR_OP_MOVE && val.as.place.proj_count > 0`, convert `val.kind` to `VSS_MIR_OP_COPY` so `say *r` performs a non-consuming read while `make t: Text = *r` continues to reject moving out of a borrow.

### 1.5 Uncommitted `ownership.c` `VSS_MIR_RVAL_REF` Handling — **FIXED**
- **Root Cause:** `VSS_MIR_RVAL_REF` was added in M6 without a `case VSS_MIR_RVAL_REF:` in `check_rvalue` (`ownership.c`).
- **Fix:** Integrated `case VSS_MIR_RVAL_REF: break;` in `ownership.c` so `borrow.c` remains the single authority for borrow-of-invalid-owner (`E0313`) without diagnostic shadowing or double-counting.
