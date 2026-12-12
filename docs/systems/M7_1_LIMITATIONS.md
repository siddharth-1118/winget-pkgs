# M7.1 Known Limitations & Remaining Scope

1. **Moving out of `edit Text` (`make t: Text = *r_edit`):** `check_place_conflict` currently emits `E0312` only when moving/writing through `view` references; moving a non-Copy field or deref out of an `edit` reference without replacement is not yet separately diagnosed.
2. **Root `vss.exe` Binary:** The root `vss.exe` in the repository root is an older build without `check-systems`; `vss\vss.exe` is the up-to-date Systems-enabled binary built by `vss/Makefile.win`.
3. **Deferred M7/M8+ Items:** Member `task drop` body MIR lowering, mixed `['a, T]` type+lifetime parameters, and Polonius-style conditional return borrows remain deferred per `M7_LIMITATIONS.md`.
