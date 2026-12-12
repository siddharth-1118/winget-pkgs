# M8 Verified Safety Invariants

1. **Ownership Invariant:** Every local `l` has state `own[l] in {UNINIT, INIT, MOVED, MAYBE_MOVED, DROPPED}` at every CFG program point; any read, move, or projection-write (`*l`, `l.f`, `l[i]`) requires `own[l] == INIT`.
2. **Borrow Exclusivity Invariant:** For any two active loans `L1, L2` with `vss_borrow_places_conflict(L1.place, L2.place) == true`, at most one may be `edit` (`is_mut == true`), and if either is `edit`, no other `view` or `edit` loan may overlap it.
3. **Owner Access Invariant:** While any loan `L` overlapping place `P` is live (per backward NLL liveness), `P` cannot be mutated or moved (`E0314`) or dropped (`E0315`); if `L` is `edit`, `P` also cannot be read directly (`E0314`).
4. **Move-Out Invariant:** Non-Copy values cannot be moved out of `view` (`E0312`) or `edit` (`E0316`) references.
5. **Lifetime & Escape Invariant:** No reference local `r` may hold provenance of a loan `L` with `L.owner_scope_depth > r.scope_depth` (`E0320`), nor return a local loan (`E0320`), nor violate declared `'b: 'a` outlives constraints (`E0323`).
6. **Drop-Check Invariant:** For any `shape` with `task drop` containing references, `STMT_DROP` is treated as a liveness use in `compute_nll_liveness`, keeping borrowed provenance active until destruction.
7. **Bounds Invariant:** Constant `[T; N]` array indices satisfy `0 <= idx < N` at compile time (`E0215`); dynamic indices are bounds-checked at runtime in `vm.c`.
8. **Type & Cast Invariant:** `vss_sys_type_is_cast_valid` forbids casting references, `Text`, `Shape`, or aggregates to/from integers or unrelated types (`E0204`).
9. **CFG Integrity Invariant:** `vss_mir_cfg_validate` verifies all reachable blocks have valid terminators and target indices before borrow/NLL analysis (`E0400`).
