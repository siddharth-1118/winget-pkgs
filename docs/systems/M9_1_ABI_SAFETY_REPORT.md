# M9.1 C ABI & Rust Bridge Safety Report

**Audited Files:** `vss/include/systems/cranelift_bridge.h`, `vss/cranelift_bridge/src/lib.rs`, `vss/src/systems/backend.c`

---

## Verified Guarantees

| Property | Mechanism | Test Evidence |
|---|---|---|
| **Panic Containment** | Every `#[no_mangle] pub extern "C"` function wrapped in `catch_unwind(AssertUnwindSafe(...))`; panics convert to `0`/`NULL` + error string. | `c_sys_m9_1.exe`, `cargo test` |
| **Pointer & Slice Validation** | `slice_from_raw` rejects `ptr == NULL && count > 0`, unaligned pointers, and `count > isize::MAX / size_of::<T>()`. | `c_sys_m9_1.exe`, `cargo test` |
| **Enum & Tag Validation** | `VssClType`, `VssClOperandKind`, `VssClRvalueKind`, `VssClStmtKind`, `VssClTermKind`, `VssClBinOp`, `VssClUnOp` reject unknown tags with `Err`. | `c_sys_m9_1.exe` (tag `999`) |
| **Bounds & Type Checks** | `dest_local`, `addr_local`, `entry_bb`, `target_bb`, `false_bb` bounds-checked; `CALL` arg count/types, `RETURN` type, and `DEREF` pointer type (`12`) verified. | `c_sys_m9_1.exe` |
| **Global Alignment & Redeclaration** | Non-power-of-two `align` rejected; mismatched duplicate `vss_cl_declare_function` rejected. | `c_sys_m9_1.exe`, `cargo test` |
| **Error Recovery & Memory Safety** | `codegen_ctx.clear()` + `FunctionBuilderContext::new()` on error; `vss_cl_free_string` frees Rust `CString`s; ASan clean. | `c_sys_m9_1_asan.exe` (0 ASan errors) |
