# M9.1 Reference, Stack-Lifetime & Function ABI Report

**Verified Binary:** `m9_1_native_verifier.exe` (linked against `m9_1_suite.obj`)

## 1. Reference & Stack-Lifetime Verification
- **Stack Slots & Synchronization:** Address-taken locals (`view x`, `edit x`) receive Cranelift `ExplicitSlot`s; reads/writes synchronize via `stack_load`/`stack_store` (`load_local`/`store_local`) so mutations through `*r` are visible to subsequent owner reads.
- **Parameter & Return References:** Verified `add_via_refs(dst: edit i64, src: view i64)` and `pick_ref['a](cond: Bool, a: edit 'a i64, b: edit 'a i64) -> edit 'a i64` called both from VSS (`test_ref_lifecycle() == 55`) and directly from C (`&a`, `&b`).
- **Borrow Checker Enforcement:** Attempting to borrow `view x` while `chosen` (`pick_ref(..., edit x, edit y)`) is live is still statically rejected with `E0311` before codegen.

## 2. Function ABI & Calling Convention (Windows x64)
- **Calling Convention:** `WindowsFastcall` (`isa.default_call_conv()`).
- **Verified Features:** Scalar args/returns across `i8`..`u64`, `f32`, `f64`, `Bool`, pointer refs; recursion (`fib_rec(10) == 55`); nested calls (`nested_call(10) == 89`); 8-argument register+stack passing (`sum8(1..8) == 36`); bi-directional C <-> VSS calls.
